#include "ui/extras.h"

#include "core/background.h"
#include "core/diagnosis.h"

#include <QClipboard>
#include <QDateTime>
#include <QFileDialog>
#include <QGuiApplication>
#include <QStandardPaths>

namespace grafite {
using namespace Qt::StringLiterals;

Extras::Extras(Controller &app, QObject *parent) : QObject(parent), m_app(app), m_db(app.database()) {
    m_tick.setInterval(20000);
    connect(&m_tick, &QTimer::timeout, this, [this] { lookAtTheClock(QDateTime::currentSecsSinceEpoch()); });
    connect(&app, &Controller::settingsChanged, this, &Extras::watchDownloads);
    connect(&app, &Controller::gameClosed, this, [this](const QString &id) {
        if (const Pause p = m_pauses.take(id); p.notification)
            m_notifier->closeNotification(p.notification);
    });
    connect(&m_arrivals, &Arrivals::found, this, &Extras::onArrived);
}

Extras::~Extras() {
    transfer::discard(m_package);
    if (m_started && !m_watching.isEmpty())
        m_db.setSetting(u"arrivals:since"_s, QString::number(QDateTime::currentSecsSinceEpoch()));
}

void Extras::start() {
    m_started = true;
    watchDownloads();
    m_tick.start();
}

// ---------------------------------------------------------------- cosa gioco?

QVariantMap Extras::suggest(int minutes, int turn) {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const auto all = suggestGames(m_app.library().games(), usualLength(m_db.closedSessions()), minutes, now, 1); // l'ordine resta lo stesso mentre si sfoglia
    if (all.isEmpty())
        return {};
    const Suggestion s = all[turn % all.size()];
    const Game g = *m_app.library().find(s.gameId);
    QString why;
    using Why = Suggestion::Why;
    switch (s.why) {
    case Why::Fits: why = tr("You usually play it for %1: it fits.").arg(m_app.duration(s.usual)); break;
    case Why::KeepGoing: why = tr("You played it %1. Pick up where you left off.").arg(m_app.when(g.lastPlayed)); break;
    case Why::Forgotten: why = tr("You played it for %1. The last time was %2.").arg(m_app.duration(g.playSeconds), m_app.when(g.lastPlayed)); break;
    case Why::NeverPlayed: why = tr("You have it, and never started it."); break;
    case Why::Any: why = g.lastPlayed ? tr("Last played %1.").arg(m_app.when(g.lastPlayed)) : tr("It is ready to play."); break;
    }
    return {{u"id"_s, g.id}, {u"title"_s, g.title}, {u"cover"_s, g.cover}, {u"hero"_s, g.hero}, {u"icon"_s, g.icon}, {u"why"_s, why}, {u"count"_s, int(all.size())}};
}

// ---------------------------------------------------------------- comandi rapidi

bool Extras::wordsMatch(const QString &text, const QString &search) const {
    const QString key = searchKey(text);
    for (const auto &w : searchKey(search).split(u' ', Qt::SkipEmptyParts))
        if (!key.contains(w))
            return false;
    return true;
}

QVariantList Extras::find(const QString &text) const {
    const QString wanted = searchKey(text).simplified();
    struct Hit {
        const Game *game;
        int rank;
    };
    QList<Hit> hits;
    for (const auto &g : m_app.library().games()) {
        if (g.hidden || !wordsMatch(g.title, text) || (wanted.isEmpty() && !g.lastPlayed))
            continue;
        const QString key = searchKey(g.title);
        int rank = key.startsWith(wanted) ? 0 : key.contains(u' ' + wanted) ? 1 : 2;
        rank = rank * 2 + (g.availability == Availability::Installed ? 0 : 1); // prima quelli che partono subito
        hits << Hit{&g, rank};
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        if (a.rank != b.rank) return a.rank < b.rank;
        if (a.game->lastPlayed != b.game->lastPlayed) return a.game->lastPlayed > b.game->lastPlayed;
        return a.game->title.compare(b.game->title, Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const auto &h : hits.mid(0, wanted.isEmpty() ? 5 : 8))
        out << QVariantMap{{u"id"_s, h.game->id}, {u"title"_s, h.game->title}, {u"cover"_s, h.game->cover}, {u"icon"_s, h.game->icon}, {u"ready"_s, h.game->availability == Availability::Installed}};
    return out;
}

// ---------------------------------------------------------------- perché non parte?

QVariantList Extras::diagnose(const QString &id) {
    const auto g = m_db.game(id);
    if (!g)
        return {};
    QVariantList out;
    for (const auto &f : grafite::diagnose(*g, m_app.launcher().context(), m_app.log(id)))
        out << QVariantMap{{u"id"_s, f.id}, {u"title"_s, f.title}, {u"about"_s, f.about}, {u"fix"_s, int(f.fix)}, {u"value"_s, f.value}, {u"clue"_s, f.clue}};
    return out;
}

bool Extras::applyFix(const QString &id, int fix, const QString &value) {
    auto g = m_db.game(id);
    if (!g || m_app.launcher().isActive(id))
        return false;
    using Fix = Finding::Fix;
    switch (Fix(fix)) {
    case Fix::Environment:
        m_app.update(id, u"environment"_s, g->environment.trimmed() + (g->environment.trimmed().isEmpty() ? QString() : u"\n"_s) + value);
        return true;
    case Fix::Runner:
        m_app.update(id, u"runner"_s, value);
        return true;
    case Fix::Executable:
        if (makeExecutable(g->program))
            return true;
        emit m_app.message(tr("The permission could not be changed. The file may belong to another user."));
        return false;
    case Fix::NewPrefix:
        if (!g->prefix.isEmpty()) { // l'ha scelto l'utente: potrebbe servire ad altri programmi
            emit m_app.message(tr("This game uses a folder you chose. Remove it yourself if nothing else needs it: %1").arg(g->prefix));
            return false;
        }
        return m_app.trashPrefix(*g);
    case Fix::Winetricks: {
        const auto &tools = m_app.launcher().context().tools;
        const Runner *runner = runnerFor(*g, m_app.launcher().context());
        const bool proton = runner && runner->type == Runner::Type::Proton;
        g->prefix = prefixFor(*g, m_app.launcher().context());
        g->launchOptions.clear();
        g->gamemode = g->mangohud = g->gamescope = false;
        g->title = u"Winetricks (%1)"_s.arg(g->title);
        g->arguments = u"-q "_s + value;
        if (proton && !tools.umu.isEmpty()) {
            g->program = u"winetricks"_s;
        } else {
            g->kind = Kind::Native;
            g->program = tools.winetricks;
            g->environment = u"WINEPREFIX="_s + (proton ? g->prefix + u"/pfx"_s : g->prefix);
        }
        if (const QString error = m_app.launcher().launchTransient(*g, u"tool:"_s + id); !error.isEmpty())
            emit m_app.failed(g->title, error, QString());
        else
            emit m_app.message(tr("Winetricks is adding what is missing. When it closes, try the game again."));
        return false;
    }
    case Fix::ChooseFile:
        if (const QString file = m_app.chooseFile(tr("Choose the game's file"), QString()); !file.isEmpty()) {
            m_app.update(id, u"program"_s, file);
            return true;
        }
        return false;
    case Fix::CopyCommand:
        QGuiApplication::clipboard()->setText(value);
        emit m_app.message(tr("Copied. Paste it in a terminal."));
        return false;
    case Fix::None: break;
    }
    return false;
}

// ---------------------------------------------------------------- pause

void Extras::lookAtTheClock(qint64 now) {
    const int every = m_app.settings()[u"breakEvery"_s].toInt() * 60;
    if (every <= 0)
        return;
    for (const auto &a : m_app.launcher().active()) {
        if (a.transient || !a.startedAt)
            continue;
        Pause &p = m_pauses[a.game.id];
        const int due = int((now - a.startedAt) / every);
        if (due <= p.reminded)
            continue;
        p.reminded = due;
        p.notification = m_notifier->notify(tr("Time for a break"), tr("You have been playing %1 for %2. Stand up, look away from the screen, drink something.").arg(a.game.title, m_app.duration(now - a.startedAt)), p.notification);
    }
}

// ---------------------------------------------------------------- giochi appena scaricati

void Extras::watchDownloads() {
    if (!m_started)
        return;
    const QString chosen = m_db.setting(u"arrivalsFolder"_s);
    const QString folder = !m_app.settings()[u"arrivals"_s].toBool() || m_app.firstRun() ? QString()
                           : chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) : chosen;
    if (folder == m_watching)
        return;
    m_watching = folder;
    if (folder.isEmpty())
        return m_arrivals.stop();
    const QString now = QString::number(QDateTime::currentSecsSinceEpoch());
    const qint64 since = m_db.setting(u"arrivals:since"_s, now).toLongLong();
    m_db.setSetting(u"arrivals:since"_s, QString::number(since));
    m_arrivals.watch({folder}, since);
}

void Extras::onArrived(const QList<Candidate> &found) {
    m_db.setSetting(u"arrivals:since"_s, QString::number(QDateTime::currentSecsSinceEpoch() + 1));
    QVariantList fresh;
    for (const auto &c : found)
        if (const auto item = m_app.candidate(c.path, c.title, c.type); !item[u"known"_s].toBool())
            fresh << item;
    if (!fresh.isEmpty())
        emit arrived(fresh);
}

// ---------------------------------------------------------------- trasloco

transfer::Places Extras::places() const { return {m_app.dataDir(), m_app.home(), m_db.setting(u"savesDir"_s, m_app.dataDir() + u"/saves"_s)}; }

void Extras::openLibrary() {
    const QString file = QFileDialog::getOpenFileName(nullptr, tr("Open a library file"), m_app.home(), tr("Grafite library") + u" (*.grafite)"_s);
    if (!file.isEmpty())
        openFrom(file);
}

void Extras::openFrom(const QString &file) {
    if (m_transferring)
        return;
    forgetLibrary();
    m_transferring = true;
    emit transferChanged();
    inBackground(this, [file, where = places()] { return transfer::open(file, where); }, [this](const transfer::Package &package) {
        m_transferring = false;
        if (package.error.isEmpty())
            m_package = package;
        emit transferChanged();
        if (!package.error.isEmpty())
            emit m_app.failed(tr("This file cannot be opened"),
                              package.error == u"newer" ? tr("It was made by a newer version of Grafite. Update this one first.")
                                                        : tr("It is not a Grafite library, or it was damaged on the way."), QString());
    });
}

QVariantMap Extras::package() const {
    if (m_package.dir.isEmpty())
        return {};
    return {{u"games"_s, m_package.games}, {u"sessions"_s, m_package.sessions}, {u"entries"_s, m_package.entries}, {u"saves"_s, m_package.saves}, {u"when"_s, m_app.when(m_package.madeAt)}};
}

void Extras::forgetLibrary() {
    transfer::discard(m_package);
    m_package = {};
    emit transferChanged();
}

void Extras::importLibrary() {
    if (m_transferring || m_package.dir.isEmpty())
        return;
    m_transferring = true;
    emit transferChanged();
    inBackground(this, [package = m_package, where = places()] { return transfer::adoptFiles(package, where); }, [this](bool ok) {
        const auto merged = transfer::merge(m_db, m_package.library, places(), [this](const QJsonObject &rules) { return m_app.pro().cleanRules(rules); });
        m_transferring = false;
        forgetLibrary();
        m_app.refresh();
        emit m_app.settingsChanged();
        emit m_app.languageChanged(m_app.setLanguageFromSettings());
        emit themeChosen(m_db.setting(u"theme"_s));
        m_app.rescan(); // ritrova i giochi già installati qui
        emit m_app.message(ok ? tr("%n game(s) added.", nullptr, merged.added) : tr("The library was added, but some pictures or copies could not be written. Check the free space."));
    });
}

} // namespace grafite
