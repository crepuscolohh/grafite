#include "ui/discover.h"

#include "core/achievements.h"
#include "core/background.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QJsonArray>
#include <QLocale>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

constexpr qint64 kDay = 86400;
qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

QStringList strings(const QJsonValue &array) {
    QStringList out;
    for (const auto &v : array.toArray())
        out << v.toString();
    return out;
}

} // namespace

Discover::Discover(Controller &app, QObject *parent) : QObject(parent), m_app(app), m_db(app.database()) {
    m_opener = [](const QUrl &url) { QDesktopServices::openUrl(url); };
    connect(&app, &Controller::currentChanged, this, &Discover::onCurrent);
    connect(&app, &Controller::libraryChanged, this, &Discover::genresChanged);
    connect(&app, &Controller::gameClosed, this, [this](const QString &id) { if (id == m_shown) readAchievements(); });
    connect(&app, &Controller::languageChanged, this, [this] { m_shown.clear(); onCurrent(); }, Qt::QueuedConnection); // dopo aver caricato le traduzioni nuove
    m_hourly.setInterval(3600 * 1000);
    connect(&m_hourly, &QTimer::timeout, this, &Discover::onHour);
    m_pace.setInterval(1700); // il catalogo di Steam accetta circa 200 richieste ogni cinque minuti
    connect(&m_pace, &QTimer::timeout, this, [this] {
        if (m_waiting.isEmpty())
            return stopLooking();
        const QString id = m_waiting.takeFirst();
        search(id, [this, id](const QString &appId, const QString &error) { appId.isEmpty() ? finish(id, {}, error) : fetch(id, appId, false); });
        emit factsChanged();
    });
}

void Discover::start() {
    onHour();
    m_hourly.start();
}

void Discover::onHour() {
    const auto settings = m_app.settings();
    if (settings[u"checkVersion"_s].toBool() && now() - m_db.setting(u"versionChecked"_s).toLongLong() > kDay)
        checkRelease(true);
    if (settings[u"freeAlerts"_s].toBool() && now() - m_db.setting(u"freeChecked"_s).toLongLong() > kDay / 4)
        loadFree(true);
}

void Discover::openPage(const QUrl &url) {
    if (url.scheme() == u"https" || url.scheme() == u"http") // mai un file o un programma, da ciò che arriva dalla rete
        m_opener(url);
}

QString Discover::country() {
    const QString code = QLocale::territoryToCode(QLocale::system().territory());
    return code.size() == 2 ? code : u"US"_s;
}

// ---------------------------------------------------------------- informazioni

// Su Linux il giudizio di ProtonDB serve solo a ciò che non è nato per Linux.
bool Discover::canRunElsewhere(const Game &g) { return g.kind == Kind::Windows || g.kind == Kind::Steam; }

void Discover::onCurrent() {
    const QString id = m_app.currentId();
    if (id == m_shown) {
        emit factsChanged();
        return;
    }
    m_shown = id;
    m_achievements.clear();
    emit factsChanged();
    emit achievementsChanged();
    const Game *g = m_app.library().find(id);
    if (!g)
        return;
    readAchievements();
    if (!m_app.settings()[u"onlineInfo"_s].toBool())
        return;
    const auto &info = g->info;
    const bool old = now() - info["at"_L1].toInteger() > 30 * kDay, other = info["language"_L1].toString() != m_app.language() && !info["missing"_L1].toBool();
    if (info.isEmpty() || old || other)
        look(id);
    else if (const QString appId = info["appId"_L1].toString(); !appId.isEmpty() && !m_news.contains(appId))
        loadNews(appId);
}

QVariantMap Discover::facts() const {
    const Game *g = m_app.library().find(m_shown);
    if (!g)
        return {};
    const auto &i = g->info;
    const QString appId = i["appId"_L1].toString(), tier = i["proton"_L1].toString();
    QStringList genres;
    for (const auto &id : strings(i["genres"_L1]))
        genres << genreName(id);
    QVariantList news;
    for (const auto &n : m_news.value(appId))
        news << QVariantMap{{u"title"_s, n.title}, {u"when"_s, m_app.when(n.date)}, {u"url"_s, n.url}};
    return {{u"known"_s, !appId.isEmpty()},
            {u"missing"_s, i["missing"_L1].toBool()},
            {u"about"_s, i["about"_L1].toString()},
            {u"by"_s, strings(i["developers"_L1]).join(u", "_s)},
            {u"genres"_s, genres.join(u", "_s)},
            {u"released"_s, i["released"_L1].toString()},
            {u"score"_s, i["score"_L1].toInt()},
            {u"controller"_s, i["controller"_L1].toBool()},
            {u"proton"_s, tier},
            {u"protonName"_s, protonDbName(tier)},
            {u"protonPage"_s, QUrl(u"https://www.protondb.com/app/"_s + appId)},
            {u"page"_s, QUrl(u"https://store.steampowered.com/app/"_s + appId)},
            {u"news"_s, news}};
}

int Discover::unknown() const {
    int n = 0;
    for (const auto &g : m_app.library().games())
        n += !g.hidden && g.info.isEmpty() && g.source != Source::Menu;
    return n;
}

QVariantList Discover::genres() const {
    QStringList found;
    for (const auto &g : m_app.library().games())
        if (!g.hidden)
            found << strings(g.info["genres"_L1]);
    found.removeDuplicates();
    QVariantList out;
    for (const auto &id : std::as_const(found))
        if (const QString name = genreName(id); !name.isEmpty())
            out << QVariantMap{{u"id"_s, id}, {u"name"_s, name}};
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"name"_s].toString().localeAwareCompare(b.toMap()[u"name"_s].toString()) < 0; });
    return out;
}

void Discover::look(const QString &id) {
    if (m_looking.contains(id))
        return;
    m_looking << id;
    emit factsChanged();
    search(id, [this, id](const QString &appId, const QString &error) { appId.isEmpty() ? finish(id, {}, error) : fetch(id, appId, true); });
}

void Discover::search(const QString &id, std::function<void(const QString &, const QString &)> done) {
    const auto g = m_db.game(id);
    if (!g)
        return done({}, u"gone"_s);
    const QString known = g->kind == Kind::Steam ? g->sourceId : g->info["appId"_L1].toString();
    if (!known.isEmpty())
        return done(known, {});
    // Come per le copertine: si accetta solo un titolo identico.
    m_app.artwork().search(g->title, [wanted = searchKey(g->title).remove(u' '), done = std::move(done)](const QList<ArtMatch> &matches, const QString &error) {
        for (const auto &m : matches)
            if (searchKey(m.name).remove(u' ') == wanted)
                return done(m.appId, {});
        done({}, error);
    });
}

void Discover::fetch(const QString &id, const QString &appId, bool withNews) {
    const QString language = m_app.language();
    m_fetcher.get(detailsUrl(appId, language), [=, this](const QByteArray &body, const QString &error) {
        auto info = parseDetails(body, appId, language);
        const auto g = m_db.game(id);
        if (!error.isEmpty() || !g || !canRunElsewhere(*g))
            return finish(id, info, error);
        m_fetcher.get(protonDbUrl(appId), [=, this](const QByteArray &reply, const QString &) mutable {
            if (const QString tier = parseProtonDb(reply); !tier.isEmpty()) { // i giochi mai provati rispondono con un errore
                info["appId"_L1] = appId;
                info["proton"_L1] = tier;
            }
            finish(id, info, {});
        });
    });
    if (withNews)
        loadNews(appId);
}

void Discover::finish(const QString &id, QJsonObject info, const QString &error) {
    const bool asked = m_looking.remove(id);
    auto g = m_db.game(id);
    if (g && error.isEmpty()) {
        if (info.isEmpty())
            info = {{"missing"_L1, true}};
        info["at"_L1] = now();
        g->info = info;
        m_db.save(*g);
        m_app.showGame(id);
        emit genresChanged();
    } else if (g && asked && id == m_shown) {
        emit m_app.message(tr("The information could not be downloaded: %1").arg(error));
    }
    emit factsChanged();
}

void Discover::loadNews(const QString &appId) {
    m_fetcher.get(newsUrl(appId), [this, appId](const QByteArray &body, const QString &error) {
        if (!error.isEmpty())
            return;
        m_news.insert(appId, parseNews(body));
        emit factsChanged();
    });
}

void Discover::lookForAll() {
    m_waiting.clear();
    for (const auto &g : m_app.library().games())
        if (!g.hidden && g.info.isEmpty() && g.source != Source::Menu)
            m_waiting << g.id;
    if (!m_waiting.isEmpty())
        m_pace.start();
    emit factsChanged();
}

void Discover::stopLooking() {
    m_pace.stop();
    m_waiting.clear();
    emit factsChanged();
}

// ---------------------------------------------------------------- obiettivi

void Discover::readAchievements() {
    const Game *g = m_app.library().find(m_shown);
    if (!g || g->kind != Kind::Steam)
        return;
    inBackground(this, [root = g->program, appId = g->sourceId, language = m_app.language()] { return steamAchievements(root, appId, language); },
                 [this, id = g->id](const QList<Achievement> &all) {
        if (id != m_shown)
            return;
        QVariantList list;
        int got = 0;
        for (const auto &a : all) {
            got += a.when > 0;
            const bool secret = a.hidden && !a.when; // niente anticipazioni
            list << QVariantMap{{u"name"_s, secret ? tr("Hidden achievement") : a.name}, {u"about"_s, secret ? tr("You find out by getting it.") : a.about},
                                {u"got"_s, a.when > 0}, {u"when"_s, a.when > 1 ? m_app.when(a.when) : QString()}};
        }
        m_achievements = list.isEmpty() ? QVariantMap() : QVariantMap{{u"got"_s, got}, {u"total"_s, int(all.size())}, {u"list"_s, list}};
        emit achievementsChanged();
    });
}

// ---------------------------------------------------------------- giochi gratis

QVariantList Discover::freeGames() const {
    const QLocale locale(m_app.language());
    auto day = [&](qint64 t) { return locale.toString(QDateTime::fromSecsSinceEpoch(t), u"d MMMM, HH:mm"_s); };
    QSet<QString> owned;
    for (const auto &g : m_app.library().games())
        if (g.source == Source::Epic)
            owned << searchKey(g.title).remove(u' ');
    QVariantList out;
    for (const auto &f : m_free) {
        QUrl image = f.image;
        if (!image.isEmpty())
            image.setQuery(u"w=640&h=360&resize=1"_s); // l'originale pesa anche due megabyte
        out << QVariantMap{{u"id"_s, f.id}, {u"title"_s, f.title}, {u"image"_s, image}, {u"page"_s, f.page}, {u"now"_s, f.now},
                           {u"owned"_s, owned.contains(searchKey(f.title).remove(u' '))},
                           {u"when"_s, f.now ? tr("Free until %1").arg(day(f.until)) : tr("Free from %1").arg(day(f.from))}};
    }
    return out;
}

void Discover::loadFree(bool quietly) {
    if (m_freeBusy)
        return;
    m_freeBusy = true;
    m_freeError.clear();
    emit freeChanged();
    m_fetcher.get(freeGamesUrl(country()), [this, quietly](const QByteArray &body, const QString &error) {
        m_freeBusy = false;
        if (error.isEmpty()) {
            m_free = parseFreeGames(body, now());
            m_db.setSetting(u"freeChecked"_s, QString::number(now()));
            const QStringList seen = m_db.setting(u"freeSeen"_s).split(u' ', Qt::SkipEmptyParts);
            QStringList ids, fresh;
            for (const auto &f : std::as_const(m_free))
                if (f.now) {
                    ids << f.id;
                    if (!seen.contains(f.id))
                        fresh << f.title;
                }
            m_db.setSetting(u"freeSeen"_s, ids.join(u' '));
            if (quietly && !fresh.isEmpty())
                emit announce(tr("Free on Epic Games"), fresh.join(u", "_s));
        } else if (!quietly) {
            m_freeError = error;
        }
        emit freeChanged();
    });
}

// ---------------------------------------------------------------- nuove versioni

QVariantMap Discover::release() const {
    if (!isNewer(m_release.version, m_app.version()))
        return {};
    return {{u"version"_s, m_release.version}, {u"page"_s, m_release.page}};
}

void Discover::checkRelease(bool quietly) {
    if (m_checking)
        return;
    m_checking = true;
    emit releaseChanged();
    m_fetcher.get(latestReleaseUrl(), [this, quietly](const QByteArray &body, const QString &error) {
        m_checking = false;
        if (error.isEmpty()) {
            m_release = parseRelease(body);
            m_db.setSetting(u"versionChecked"_s, QString::number(now()));
        }
        const bool newer = isNewer(m_release.version, m_app.version());
        if (quietly && newer)
            emit announce(tr("Grafite %1 is out").arg(m_release.version), tr("You find it in the settings."));
        else if (!quietly && !error.isEmpty())
            emit m_app.message(tr("The new versions could not be checked: %1").arg(error));
        else if (!quietly && !newer)
            emit m_app.message(tr("You have the latest version."));
        emit releaseChanged();
    });
}

} // namespace grafite
