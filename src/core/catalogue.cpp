#include "core/catalogue.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QVersionNumber>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

QUrl address(const QString &base, std::initializer_list<std::pair<QString, QString>> items) {
    QUrl url(base);
    QUrlQuery q;
    for (const auto &[key, value] : items)
        q.addQueryItem(key, value);
    url.setQuery(q);
    return url;
}

QString plain(QString text) {
    static const QRegularExpression tag(u"<[^>]*>"_s), number(u"&#(\\d+);"_s);
    text.replace(QRegularExpression(u"<br\\s*/?>"_s), u" "_s).remove(tag);
    for (auto m = number.match(text); m.hasMatch(); m = number.match(text))
        text.replace(m.capturedStart(), m.capturedLength(), QString(QChar(ushort(m.captured(1).toUInt()))));
    for (const auto &[from, to] : {std::pair{u"&quot;"_s, u"\""_s}, {u"&lt;"_s, u"<"_s}, {u"&gt;"_s, u">"_s}, {u"&nbsp;"_s, u" "_s}, {u"&amp;"_s, u"&"_s}})
        text.replace(from, to);
    return text.simplified();
}

QJsonObject object(const QByteArray &json) { return QJsonDocument::fromJson(json).object(); }
qint64 moment(const QJsonValue &iso) { return QDateTime::fromString(iso.toString(), Qt::ISODate).toSecsSinceEpoch(); }
// Si aprono solo pagine web: un indirizzo che arriva dalla rete non deve poter avviare altro.
QUrl webPage(const QString &text) {
    const QUrl url(text);
    return url.scheme() == u"https" || url.scheme() == u"http" ? url : QUrl();
}

} // namespace

QString steamLanguage(const QString &code) {
    static const QHash<QString, QString> names{{u"it"_s, u"italian"_s}, {u"es"_s, u"spanish"_s}, {u"fr"_s, u"french"_s}, {u"de"_s, u"german"_s}, {u"pt"_s, u"brazilian"_s}};
    return names.value(code, u"english"_s);
}

QUrl detailsUrl(const QString &appId, const QString &language) {
    return address(u"https://store.steampowered.com/api/appdetails"_s, {{u"appids"_s, appId}, {u"l"_s, steamLanguage(language)}});
}

QJsonObject parseDetails(const QByteArray &json, const QString &appId, const QString &language) {
    const auto reply = object(json)[appId].toObject();
    const auto data = reply["data"_L1].toObject();
    if (!reply["success"_L1].toBool() || data["name"_L1].toString().isEmpty())
        return {};
    QJsonArray genres;
    for (const auto &g : data["genres"_L1].toArray())
        if (const QJsonValue id = g.toObject()["id"_L1]; !genreName(id.toVariant().toString()).isEmpty())
            genres << id.toVariant().toString();
    const auto released = data["release_date"_L1].toObject();
    return {{"appId"_L1, appId}, {"about"_L1, plain(data["short_description"_L1].toString())}, {"developers"_L1, data["developers"_L1].toArray()},
            {"publishers"_L1, data["publishers"_L1].toArray()}, {"genres"_L1, genres}, {"released"_L1, released["date"_L1].toString()},
            {"score"_L1, data["metacritic"_L1].toObject()["score"_L1].toInt()}, {"controller"_L1, data["controller_support"_L1].toString() == u"full"}, {"language"_L1, language}};
}

QString genreName(const QString &id) {
    static const QHash<QString, const char *> names{
        {u"1"_s, QT_TRANSLATE_NOOP("Genre", "Action")},      {u"2"_s, QT_TRANSLATE_NOOP("Genre", "Strategy")},   {u"3"_s, QT_TRANSLATE_NOOP("Genre", "Role-playing")},
        {u"4"_s, QT_TRANSLATE_NOOP("Genre", "Casual")},      {u"9"_s, QT_TRANSLATE_NOOP("Genre", "Racing")},     {u"18"_s, QT_TRANSLATE_NOOP("Genre", "Sports")},
        {u"23"_s, QT_TRANSLATE_NOOP("Genre", "Indie")},      {u"25"_s, QT_TRANSLATE_NOOP("Genre", "Adventure")}, {u"28"_s, QT_TRANSLATE_NOOP("Genre", "Simulation")},
        {u"29"_s, QT_TRANSLATE_NOOP("Genre", "Massively multiplayer")}, {u"37"_s, QT_TRANSLATE_NOOP("Genre", "Free to play")}, {u"70"_s, QT_TRANSLATE_NOOP("Genre", "Early access")},
    };
    const char *name = names.value(id);
    return name ? QCoreApplication::translate("Genre", name) : QString();
}

QUrl protonDbUrl(const QString &appId) { return QUrl(u"https://www.protondb.com/api/v1/reports/summaries/%1.json"_s.arg(appId)); }

QString parseProtonDb(const QByteArray &json) {
    const QString tier = object(json)["tier"_L1].toString();
    return protonDbName(tier).isEmpty() ? QString() : tier;
}

QString protonDbName(const QString &tier) {
    static const QHash<QString, const char *> names{
        {u"platinum"_s, QT_TRANSLATE_NOOP("ProtonDb", "Platinum: runs perfectly")}, {u"gold"_s, QT_TRANSLATE_NOOP("ProtonDb", "Gold: runs after small changes")},
        {u"silver"_s, QT_TRANSLATE_NOOP("ProtonDb", "Silver: runs with some problems")}, {u"bronze"_s, QT_TRANSLATE_NOOP("ProtonDb", "Bronze: runs badly")},
        {u"borked"_s, QT_TRANSLATE_NOOP("ProtonDb", "Does not run")},
    };
    const char *name = names.value(tier);
    return name ? QCoreApplication::translate("ProtonDb", name) : QString();
}

QUrl newsUrl(const QString &appId) {
    return address(u"https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/"_s, {{u"appid"_s, appId}, {u"count"_s, u"5"_s}, {u"maxlength"_s, u"1"_s}, {u"format"_s, u"json"_s}});
}

QList<NewsItem> parseNews(const QByteArray &json) {
    QList<NewsItem> out;
    for (const auto &v : object(json)["appnews"_L1].toObject()["newsitems"_L1].toArray()) {
        const auto o = v.toObject();
        const NewsItem item{plain(o["title"_L1].toString()), webPage(o["url"_L1].toString().replace(u' ', u"%20"_s)), o["date"_L1].toInteger()};
        if (!item.title.isEmpty() && !item.url.isEmpty())
            out << item;
    }
    return out;
}

QUrl freeGamesUrl(const QString &country) {
    return address(u"https://store-site-backend-static.ak.epicgames.com/freeGamesPromotions"_s, {{u"locale"_s, u"en-US"_s}, {u"country"_s, country}, {u"allowCountries"_s, country}});
}

QList<FreeGame> parseFreeGames(const QByteArray &json, qint64 now) {
    QList<FreeGame> out;
    const auto elements = object(json)["data"_L1].toObject()["Catalog"_L1].toObject()["searchStore"_L1].toObject()["elements"_L1].toArray();
    for (const auto &v : elements) {
        const auto o = v.toObject();
        FreeGame g{o["id"_L1].toString(), o["title"_L1].toString().simplified(), {}, {}, 0, 0, false};
        const auto promotions = o["promotions"_L1].toObject();
        for (const char *when : {"promotionalOffers", "upcomingPromotionalOffers"})
            for (const auto &group : promotions[QLatin1String(when)].toArray())
                for (const auto &offer : group.toObject()["promotionalOffers"_L1].toArray()) {
                    const auto p = offer.toObject();
                    const QJsonValue discount = p["discountSetting"_L1].toObject()["discountPercentage"_L1];
                    const qint64 from = moment(p["startDate"_L1]), until = moment(p["endDate"_L1]);
                    // «0» è quanto resta da pagare. Gli sconti normali compaiono nello stesso elenco, e qui non interessano.
                    if (!discount.isDouble() || discount.toInt() != 0 || until <= now || (g.until && from >= g.from))
                        continue;
                    g.from = from;
                    g.until = until;
                }
        if (!g.until || g.title.isEmpty())
            continue;
        g.now = g.from <= now;
        const QStringList kinds{u"OfferImageWide"_s, u"DieselStoreFrontWide"_s, u"OfferImageTall"_s};
        qsizetype best = kinds.size();
        for (const auto &image : o["keyImages"_L1].toArray())
            if (const auto rank = kinds.indexOf(image.toObject()["type"_L1].toString()); rank >= 0 && rank < best) {
                best = rank;
                g.image = webPage(image.toObject()["url"_L1].toString().replace(u' ', u"%20"_s));
            }
        QString slug;
        for (const auto &mappings : {o["catalogNs"_L1].toObject()["mappings"_L1].toArray(), o["offerMappings"_L1].toArray()})
            for (const auto &m : mappings)
                if (slug.isEmpty())
                    slug = m.toObject()["pageSlug"_L1].toString();
        if (slug.isEmpty())
            slug = o["productSlug"_L1].toString().section(u'/', 0, 0);
        static const QRegularExpression good(u"^[A-Za-z0-9-]+$"_s); // un gioco misterioso ha "[]"
        g.page = QUrl(good.match(slug).hasMatch() ? u"https://store.epicgames.com/p/"_s + slug : u"https://store.epicgames.com/free-games"_s);
        out << g;
    }
    std::stable_sort(out.begin(), out.end(), [](const FreeGame &a, const FreeGame &b) { return a.now != b.now ? a.now : a.from < b.from; });
    return out;
}

QUrl latestReleaseUrl() { return QUrl(u"https://api.github.com/repos/crepuscolohh/grafite/releases/latest"_s); }

Release parseRelease(const QByteArray &json) {
    const auto o = object(json);
    static const QRegularExpression number(u"\\d+\\.\\d+(?:\\.\\d+)*"_s);
    // La versione può stare nel nome («Grafite v0.4.1») oppure nell'etichetta («v0.4.1»).
    for (const char *key : {"tag_name", "name"})
        if (const auto m = number.match(o[QLatin1String(key)].toString()); m.hasMatch())
            return {m.captured(), webPage(o["html_url"_L1].toString())};
    return {};
}

bool isNewer(const QString &version, const QString &than) { return QVersionNumber::fromString(version) > QVersionNumber::fromString(than); }

QUrl runnerReleasesUrl() { return QUrl(u"https://api.github.com/repos/GloriousEggroll/proton-ge-custom/releases?per_page=10"_s); }

QList<RunnerRelease> parseRunnerReleases(const QByteArray &json, const QString &cpu) {
    const QString mine = cpu == u"arm64" ? u"aarch64"_s : cpu;
    const QStringList cpus{u"x86_64"_s, u"aarch64"_s};
    QList<RunnerRelease> out;
    for (const auto &v : QJsonDocument::fromJson(json).array()) {
        const auto o = v.toObject();
        static const QRegularExpression good(u"^[A-Za-z0-9._-]+$"_s); // diventa il nome di una cartella
        RunnerRelease r;
        r.name = o["tag_name"_L1].toString();
        r.date = o["published_at"_L1].toString().left(10);
        if (!good.match(r.name).hasMatch() || r.name.startsWith(u'.') || o["draft"_L1].toBool())
            continue;
        for (const auto &a : o["assets"_L1].toArray()) {
            const auto asset = a.toObject();
            const QString name = asset["name"_L1].toString();
            // Le versioni vecchie non dicono il processore: erano solo per x86_64.
            const bool named = std::any_of(cpus.begin(), cpus.end(), [&](const QString &c) { return name.contains(c); });
            if (named ? !name.contains(mine) : mine != u"x86_64")
                continue;
            if (name.endsWith(u".tar.gz")) {
                r.url = webPage(asset["browser_download_url"_L1].toString());
                r.bytes = asset["size"_L1].toInteger();
                if (const QString digest = asset["digest"_L1].toString(); digest.startsWith(u"sha256:"))
                    r.sha256 = digest.mid(7).toLatin1().toLower();
            } else if (name.endsWith(u".sha512sum")) {
                r.sums = webPage(asset["browser_download_url"_L1].toString());
            }
        }
        if (!r.url.isEmpty() && (!r.sha256.isEmpty() || !r.sums.isEmpty())) // senza impronta non c'è modo di controllarla
            out << r;
    }
    return out;
}

} // namespace grafite
