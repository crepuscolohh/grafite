#include "core/stores.h"

#include "core/shellwords.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QtEndian>
#include <lzma.h>

using namespace Qt::StringLiterals;

namespace grafite {
namespace {

constexpr char kMark[] = "/.grafite.json"; // il segno delle cartelle create da Grafite

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QJsonDocument readJson(const QString &path) { return QJsonDocument::fromJson(readFile(path)); }

bool writeJson(const QString &path, const QJsonDocument &json) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path); // o tutto o niente, anche se manca la corrente
    return f.open(QIODevice::WriteOnly) && f.write(json.toJson()) >= 0 && f.commit();
}

QString firstMatch(const QString &text, std::initializer_list<const char *> patterns) {
    for (const char *p : patterns)
        if (const auto m = QRegularExpression(QString::fromLatin1(p)).match(text); m.hasMatch())
            return m.captured(1);
    return {};
}

// fuel.json ammette commenti e virgole finali, che QJsonDocument rifiuta.
QByteArray withoutComments(const QByteArray &in) {
    QByteArray out;
    bool text = false;
    for (qsizetype i = 0; i < in.size(); ++i) {
        const char c = in[i], next = i + 1 < in.size() ? in[i + 1] : '\0';
        if (text) {
            out += c;
            if (c == '\\' && next) {
                out += next;
                ++i;
            } else if (c == '"') {
                text = false;
            }
        } else if (c == '/' && next == '/') {
            while (i < in.size() && in[i] != '\n')
                ++i;
        } else if (c == '/' && next == '*') {
            const auto end = in.indexOf("*/", i + 2);
            i = end < 0 ? in.size() : end + 1;
        } else {
            text = c == '"';
            if (c == '}' || c == ']') {
                qsizetype last = out.size() - 1;
                while (last >= 0 && isspace(static_cast<unsigned char>(out[last])))
                    --last;
                if (last >= 0 && out[last] == ',')
                    out.remove(last, 1);
            }
            out += c;
        }
    }
    return out;
}

QStringList strings(const QJsonValue &array) {
    QStringList out;
    for (const auto &v : array.toArray())
        out << v.toString();
    return out;
}

Game storeGame(Source source, const QString &sourceId, const QString &title) {
    Game g;
    g.id = storeGameId(source, sourceId);
    g.source = source;
    g.sourceId = sourceId;
    g.title = title.simplified();
    g.kind = Kind::Windows;
    g.availability = Availability::NotInstalled;
    return g;
}

QString gogRegistry(const QString &storesDir) { return storesDir + u"/gog/installed.json"_s; }

} // namespace

const StoreInfo &storeInfo(Source source) {
    static const StoreInfo epic{Source::Epic, u"epic"_s, u"Epic Games"_s}, gog{Source::Gog, u"gog"_s, u"GOG"_s},
        amazon{Source::Amazon, u"amazon"_s, u"Amazon Games"_s};
    return source == Source::Epic ? epic : source == Source::Gog ? gog : amazon;
}

QString storeGameId(Source source, const QString &sourceId) { return storeInfo(source).key + u':' + sourceId; }

std::optional<StoreTool> storeTool(Source source, const QString &cpu) {
    const bool arm = cpu == u"arm64";
    if (!arm && cpu != u"x86_64")
        return std::nullopt;
    const QString suffix = arm ? u"_linux_arm64"_s : u"_linux_x86_64"_s;
    StoreTool t;
    switch (source) {
    case Source::Epic:
        t = {u"legendary"_s, u"0.20.43"_s, u"https://github.com/Heroic-Games-Launcher/legendary"_s, {},
             arm ? "e28d4bed5d7635e22093d62ed4686a4d66e9c1d8bc4f1b731f834cd16d43c86a"
                 : "2b82497051afd95670994146e6038d6e1c98a1c60c21949def668b52aef7d3f7",
             arm ? 4602094 : 4696954, true};
        t.url = QUrl(t.project + u"/releases/download/0.20.43/legendary"_s + suffix);
        return t;
    case Source::Gog:
        t = {u"gogdl"_s, u"1.4.1"_s, u"https://github.com/Heroic-Games-Launcher/heroic-gogdl"_s, {},
             arm ? "3c7cb0ebda58b1cd13797f422cfe5dcc058df72f5a0d5160ed6c9f9862758428"
                 : "685d550ee0ccc509e368da375822a44226206ffe39c5ed1bb8967014aab3dd2c",
             arm ? 978508 : 986614, true};
        t.url = QUrl(t.project + u"/releases/download/v1.4.1/gogdl"_s + suffix);
        return t;
    case Source::Amazon:
        t = {u"nile"_s, u"1.2.0"_s, u"https://github.com/imLinguin/nile"_s, {},
             arm ? "197859c629c47e4e4d7ed1d2a290b7bef1e778f891ff8ca42ba65dbb020ba751"
                 : "d73519514df9d52c50c6feec629373cc3a0d9504e087b6c7372a8ca8a95e7bfe",
             arm ? 10847400 : 11113264, false};
        t.url = QUrl(t.project + u"/releases/download/v1.2.0/nile"_s + suffix);
        return t;
    default:
        return std::nullopt;
    }
}

QString signInCode(Source source, const QString &text, bool strict) {
    const QString t = text.trimmed();
    if (t.size() > 20000)
        return {};
    switch (source) {
    case Source::Epic: {
        const QString code = firstMatch(t, {R"re(authorizationCode"?\s*[:=]\s*"?([0-9a-f]{32})\b)re", R"re([?&]code=([0-9a-f]{32})\b)re"});
        return code.isEmpty() && !strict ? firstMatch(t, {R"re(^"?([0-9a-f]{32})"?$)re"}) : code;
    }
    case Source::Gog: {
        const QString code = firstMatch(t, {R"re(on_login_success\S*[?&]code=([\w-]{20,}))re"});
        return code.isEmpty() && !strict ? firstMatch(t, {R"re([?&]code=([\w-]{20,}))re", R"re(^([\w-]{40,})$)re"}) : code;
    }
    case Source::Amazon: {
        const QString code = firstMatch(t, {R"re(openid\.oa2\.authorization_code=(\w+))re"});
        return code.isEmpty() && !strict ? firstMatch(t, {R"re(^(\w{15,})$)re"}) : code;
    }
    default:
        return {};
    }
}

// ---------------------------------------------------------------- librerie

QList<Game> parseEpicLibrary(const QByteArray &json) {
    QList<Game> out;
    for (const auto &value : QJsonDocument::fromJson(json).array()) {
        const auto item = value.toObject();
        const auto meta = item["metadata"_L1].toObject();
        if (meta.contains("mainGameItem"_L1))
            continue; // un DLC
        Game g = storeGame(Source::Epic, item["app_name"_L1].toString(), item["app_title"_L1].toString());
        if (g.sourceId.isEmpty() || g.title.isEmpty())
            continue;
        g.latest = item["asset_infos"_L1].toObject()["Windows"_L1].toObject()["build_version"_L1].toString();
        QHash<QString, QString> images;
        for (const auto &image : meta["keyImages"_L1].toArray())
            images.insert(image.toObject()["type"_L1].toString(), image.toObject()["url"_L1].toString());
        auto sized = [&](std::initializer_list<const char *> types, const char *size) {
            for (const char *type : types)
                if (const QString url = images.value(QString::fromLatin1(type)); url.startsWith(u"https://"))
                    return url + (url.contains(u'?') ? QString() : QString::fromLatin1(size));
            return QString();
        };
        QStringList dlcs;
        for (const auto &dlc : item["dlcs"_L1].toArray())
            dlcs << dlc.toObject()["app_title"_L1].toString();
        g.store = {{u"cover"_s, sized({"DieselGameBoxTall", "OfferImageTall", "Thumbnail"}, "?h=900&w=675&resize=1")},
                   {u"hero"_s, sized({"DieselGameBox", "OfferImageWide", "DieselStoreFrontWide"}, "?h=1080&w=1920&resize=1")},
                   {u"dlcs"_s, QJsonArray::fromStringList(dlcs)},
                   {u"blocked"_s, meta["customAttributes"_L1].toObject()["ThirdPartyManagedApp"_L1].toObject()["value"_L1].toString()}};
        out << g;
    }
    return out;
}

QList<Game> parseAmazonLibrary(const QByteArray &json) {
    QList<Game> out;
    for (const auto &value : QJsonDocument::fromJson(json).array()) {
        const auto product = value.toObject()["product"_L1].toObject();
        Game g = storeGame(Source::Amazon, product["id"_L1].toString(), product["title"_L1].toString());
        if (g.sourceId.isEmpty())
            continue;
        if (g.title.isEmpty())
            g.title = g.sourceId;
        const auto detail = product["productDetail"_L1].toObject(), more = detail["details"_L1].toObject();
        auto image = [&](std::initializer_list<const char *> names) {
            for (const char *name : names)
                for (const auto &from : {detail, more})
                    if (const QString url = from[QLatin1StringView(name)].toString(); url.startsWith(u"https://"))
                        return url;
            return QString();
        };
        g.store = {{u"cover"_s, image({"iconUrl", "logoUrl"})}, {u"hero"_s, image({"backgroundUrl1", "backgroundUrl2"})}};
        out << g;
    }
    return out;
}

GogPage parseGogPage(const QByteArray &json) {
    GogPage page;
    const auto root = QJsonDocument::fromJson(json).object();
    if (!root["products"_L1].isArray())
        return page;
    page.pages = qMax(1, root["totalPages"_L1].toInt());
    for (const auto &value : root["products"_L1].toArray()) {
        const auto p = value.toObject();
        const auto on = p["worksOn"_L1].toObject();
        QStringList platforms;
        if (on["Linux"_L1].toBool()) platforms << u"linux"_s;
        if (on["Windows"_L1].toBool()) platforms << u"windows"_s;
        const auto id = p["id"_L1];
        Game g = storeGame(Source::Gog, id.isString() ? id.toString() : QString::number(id.toInteger()), p["title"_L1].toString());
        if (platforms.isEmpty() || g.sourceId == u"0" || g.sourceId.isEmpty() || g.title.isEmpty())
            continue; // solo per Mac, oppure non è un gioco
        g.kind = platforms.first() == u"linux" ? Kind::Native : Kind::Windows;
        g.store = {{u"platforms"_s, QJsonArray::fromStringList(platforms)}};
        page.games << g;
    }
    return page;
}

std::pair<QString, QString> parseGogArt(const QByteArray &json) {
    const auto game = QJsonDocument::fromJson(json).object()["game"_L1].toObject();
    auto url = [&](QLatin1StringView field, const char *format) {
        QString u = game[field].toObject()["url_format"_L1].toString();
        u.replace(u"{formatter}"_s, QString::fromLatin1(format)).replace(u"{ext}"_s, u"jpg"_s);
        return u.startsWith(u"https://") ? u : QString();
    };
    return {url("vertical_cover"_L1, "_glx_vertical_cover"), url("background"_L1, "_glx_bg_top_padding_7")};
}

QString parseGogBuild(const QByteArray &json) {
    for (const auto &item : QJsonDocument::fromJson(json).object()["items"_L1].toArray())
        if (item.toObject()["branch"_L1].isNull()) // le altre sono versioni di prova
            return item.toObject()["build_id"_L1].toString();
    return {};
}

QString parseGogLinuxVersion(const QByteArray &json) {
    QString first;
    const auto installers = QJsonDocument::fromJson(json).object()["downloads"_L1].toObject()["installers"_L1].toArray();
    for (const auto &value : installers) {
        const auto i = value.toObject();
        if (i["os"_L1].toString() != u"linux")
            continue;
        const QString version = i["version"_L1].toString();
        if (i["language"_L1].toString() == u"en")
            return version;
        if (first.isEmpty())
            first = version;
    }
    return first;
}

// ---------------------------------------------------------------- installati

static InstalledGame readEpic(const QJsonObject &o) {
    InstalledGame g;
    g.sourceId = o["app_name"_L1].toString();
    g.title = o["title"_L1].toString();
    g.path = o["install_path"_L1].toString();
    g.version = o["version"_L1].toString();
    g.bytes = o["install_size"_L1].toInteger();
    g.present = !g.path.isEmpty() && QFileInfo(g.path).isDir();
    if (const QString exe = o["executable"_L1].toString(); !exe.isEmpty())
        g.program = resolveWindowsPath(g.path, exe);
    return g;
}

static InstalledGame readAmazon(const QJsonObject &o) {
    InstalledGame g;
    g.sourceId = o["id"_L1].toString();
    g.path = o["path"_L1].toString();
    g.version = o["version"_L1].toString();
    g.bytes = o["size"_L1].toInteger();
    g.present = !g.path.isEmpty() && QFileInfo(g.path).isDir();
    const auto main = QJsonDocument::fromJson(withoutComments(readFile(g.path + u"/fuel.json"_s))).object()["Main"_L1].toObject();
    if (const QString exe = main["Command"_L1].toString(); !exe.isEmpty())
        g.program = resolveWindowsPath(g.path, exe);
    g.arguments = joinWords(strings(main["Args"_L1]));
    const QString dir = main["WorkingSubdirOverride"_L1].toString();
    g.workingDir = dir.isEmpty() ? g.path : resolveWindowsPath(g.path, dir);
    return g;
}

namespace {

// Quel poco di protobuf che serve: una sequenza di campi numerati.
struct Field {
    int number = 0;
    quint64 value = 0;
    QByteArrayView bytes;
};
class Fields {
public:
    explicit Fields(QByteArrayView data) : m_data(data) {}
    bool next(Field &f) {
        quint64 key = 0;
        if (m_data.isEmpty() || !number(key))
            return false;
        f = {int(key >> 3), 0, {}};
        quint64 length = 0;
        switch (key & 7) {
        case 0: return number(f.value);
        case 1: length = 8; break;
        case 2:
            if (!number(length))
                return false;
            break;
        case 5: length = 4; break;
        default: return ok = false;
        }
        if (length > quint64(m_data.size()))
            return ok = false;
        f.bytes = m_data.first(qsizetype(length));
        m_data = m_data.sliced(qsizetype(length));
        return true;
    }
    bool ok = true;

private:
    bool number(quint64 &out) {
        out = 0;
        for (int shift = 0; shift < 64 && !m_data.isEmpty(); shift += 7) {
            const uchar c = uchar(m_data.front());
            m_data = m_data.sliced(1);
            out |= quint64(c & 0x7f) << shift;
            if (c < 0x80)
                return true;
        }
        return ok = false;
    }
    QByteArrayView m_data;
};

QByteArray unpackLzma(QByteArrayView packed) {
    constexpr qsizetype kMost = 256 * 1024 * 1024; // un elenco di file non è mai così grande
    lzma_stream stream = LZMA_STREAM_INIT;
    if (lzma_auto_decoder(&stream, quint64(kMost), 0) != LZMA_OK)
        return {};
    QByteArray out, chunk(1 << 20, Qt::Uninitialized);
    stream.next_in = reinterpret_cast<const uint8_t *>(packed.data());
    stream.avail_in = size_t(packed.size());
    lzma_ret result = LZMA_OK;
    while (result == LZMA_OK && out.size() < kMost) {
        stream.next_out = reinterpret_cast<uint8_t *>(chunk.data());
        stream.avail_out = size_t(chunk.size());
        result = lzma_code(&stream, LZMA_FINISH);
        out.append(chunk.constData(), chunk.size() - qsizetype(stream.avail_out));
    }
    lzma_end(&stream);
    return result == LZMA_STREAM_END ? out : QByteArray();
}

} // namespace

QHash<QString, qint64> parseAmazonManifest(const QByteArray &data) {
    // 4 byte con la lunghezza dell'intestazione, l'intestazione (che dice se il resto è compresso), l'elenco.
    if (data.size() < 4)
        return {};
    const quint32 header = qFromBigEndian<quint32>(data.constData());
    if (header > quint32(data.size() - 4))
        return {};
    Field f, g;
    bool packed = false;
    for (Fields all(QByteArrayView(data).sliced(4, header)); all.next(f);)
        if (f.number == 1) // compressione
            for (Fields settings(f.bytes); settings.next(g);)
                packed = packed || (g.number == 1 && g.value == 1);
    QByteArrayView body = QByteArrayView(data).sliced(4 + header);
    QByteArray unpacked;
    if (packed)
        body = unpacked = unpackLzma(body);

    QHash<QString, qint64> out;
    Fields all(body);
    while (all.next(f)) {
        if (f.number != 1)
            continue;
        Fields package(f.bytes);
        while (package.next(g)) {
            if (g.number != 2)
                continue;
            QString path;
            qint64 size = 0;
            Field h;
            Fields file(g.bytes);
            while (file.next(h)) {
                if (h.number == 1)
                    path = QString::fromUtf8(h.bytes);
                else if (h.number == 3)
                    size = qint64(h.value);
            }
            if (!file.ok || path.isEmpty())
                return {};
            out.insert(path.replace(u'\\', u'/'), size);
        }
        if (!package.ok)
            return {};
        break; // nile installa solo il primo pacchetto
    }
    return all.ok ? out : QHash<QString, qint64>();
}

bool amazonFilesComplete(const InstalledGame &game, const QString &storesDir) {
    const auto files = parseAmazonManifest(readFile(storesDir + u"/amazon/nile/manifests/"_s + game.sourceId + u".raw"_s));
    if (files.isEmpty())
        return false;
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        const QFileInfo file(game.path + u'/' + it.key());
        if (!file.isFile() || file.size() != it.value())
            return false;
    }
    return true;
}

static InstalledGame readGog(const QJsonObject &o) {
    InstalledGame g;
    g.sourceId = o["id"_L1].toString();
    g.title = o["title"_L1].toString();
    g.path = o["path"_L1].toString();
    g.version = o["version"_L1].toString();
    g.native = o["platform"_L1].toString() == u"linux";
    g.bytes = o["bytes"_L1].toInteger();
    g.present = !g.path.isEmpty() && QFileInfo(g.path).isDir();
    if (g.native) {
        g.program = g.path + u"/start.sh"_s;
        return g;
    }
    const auto tasks = readJson(g.path + u"/goggame-"_s + g.sourceId + u".info"_s).object()["playTasks"_L1].toArray();
    QJsonObject task;
    for (const auto &t : tasks)
        if (t.toObject()["isPrimary"_L1].toBool() || task.isEmpty())
            task = t.toObject();
    if (const QString exe = task["path"_L1].toString(); !exe.isEmpty())
        g.program = resolveWindowsPath(g.path, exe);
    g.arguments = task["arguments"_L1].toString();
    // Le barre rovesciate di Windows non sono caratteri di escape della shell.
    g.arguments.replace(u'\\', u"\\\\"_s);
    if (const QString dir = task["workingDir"_L1].toString(); !dir.isEmpty())
        g.workingDir = resolveWindowsPath(g.path, dir);
    return g;
}

QHash<QString, InstalledGame> readInstalled(Source source, const QString &storesDir) {
    QHash<QString, InstalledGame> out;
    auto add = [&](const InstalledGame &g) {
        if (!g.sourceId.isEmpty() && !g.path.isEmpty())
            out.insert(g.sourceId, g);
    };
    if (source == Source::Epic) {
        const auto all = readJson(storesDir + u"/epic/installed.json"_s).object();
        for (const auto &value : all)
            if (!value.toObject()["is_dlc"_L1].toBool())
                add(readEpic(value.toObject()));
    } else if (source == Source::Amazon) {
        for (const auto &value : readJson(storesDir + u"/amazon/nile/installed.json"_s).array())
            add(readAmazon(value.toObject()));
    } else if (source == Source::Gog) {
        const auto all = readJson(gogRegistry(storesDir)).object();
        for (const auto &value : all)
            add(readGog(value.toObject()));
    }
    return out;
}

void applyInstalled(Game &game, const QHash<QString, InstalledGame> &installed) {
    const auto it = installed.constFind(game.sourceId);
    if (it == installed.cend()) {
        game.availability = Availability::NotInstalled;
        game.kind = strings(game.store["platforms"_L1]).contains(u"linux"_s) ? Kind::Native : Kind::Windows;
        game.program.clear();
        game.installDir.clear();
        game.version.clear();
        game.sizeBytes = 0;
        game.store.remove("args"_L1);
        game.store.remove("cwd"_L1);
        return;
    }
    game.availability = it->present ? Availability::Installed : Availability::Unavailable;
    game.kind = it->native ? Kind::Native : Kind::Windows;
    game.installDir = it->path;
    game.version = it->version;
    game.sizeBytes = it->bytes;
    if (!it->present)
        return; // con il disco scollegato si conserva quello che si sapeva
    game.program = it->program;
    game.store[u"args"_s] = it->arguments;
    game.store[u"cwd"_s] = it->workingDir;
}

bool writeGogInstalled(const QString &storesDir, const InstalledGame &game) {
    auto all = readJson(gogRegistry(storesDir)).object();
    all[game.sourceId] = QJsonObject{{u"id"_s, game.sourceId}, {u"title"_s, game.title},
                                     {u"path"_s, game.path},   {u"version"_s, game.version},
                                     {u"bytes"_s, game.bytes}, {u"platform"_s, game.native ? u"linux"_s : u"windows"_s}};
    return writeJson(gogRegistry(storesDir), QJsonDocument(all));
}

bool dropGogInstalled(const QString &storesDir, const QString &sourceId) {
    auto all = readJson(gogRegistry(storesDir)).object();
    all.remove(sourceId);
    return writeJson(gogRegistry(storesDir), QJsonDocument(all));
}

QString accountName(Source source, const QString &storesDir) {
    switch (source) {
    case Source::Epic: return readJson(storesDir + u"/epic/user.json"_s).object()["displayName"_L1].toString();
    case Source::Gog: return readJson(storesDir + u"/gog/account.json"_s).object()["username"_L1].toString();
    case Source::Amazon: return readJson(storesDir + u"/amazon/nile/current_user.json"_s).object()["name"_L1].toString();
    default: return {};
    }
}

bool isSignedIn(Source source, const QString &storesDir) {
    switch (source) {
    case Source::Epic: return !readJson(storesDir + u"/epic/user.json"_s).object().isEmpty();
    case Source::Gog: return !readJson(storesDir + u"/gog/auth.json"_s).object().isEmpty();
    case Source::Amazon: return !readJson(storesDir + u"/amazon/nile/current_user.json"_s).object()["user_id"_L1].toString().isEmpty();
    default: return false;
    }
}

// ---------------------------------------------------------------- installazione

bool readProgress(const QString &line, Progress &progress) {
    static const QRegularExpression percent(uR"re(= Progress: (\d+(?:\.\d+)?))re"_s), left(uR"re(ETA: (\d+):(\d+):(\d+))re"_s),
        speed(uR"re(\+ Download\s*- (\d+(?:\.\d+)?) MiB/s)re"_s);
    if (const auto m = percent.match(line); m.hasMatch()) {
        progress.percent = qBound(0.0, m.captured(1).toDouble(), 100.0);
        if (const auto t = left.match(line); t.hasMatch())
            progress.secondsLeft = t.captured(1).toInt() * 3600 + t.captured(2).toInt() * 60 + t.captured(3).toInt();
        return true;
    }
    if (const auto m = speed.match(line); m.hasMatch()) {
        progress.bytesPerSecond = m.captured(1).toDouble() * 1024 * 1024;
        return true;
    }
    return false;
}

InstallPlan parsePlan(Source source, const QByteArray &json, const QString &language) {
    InstallPlan plan;
    const auto root = QJsonDocument::fromJson(json).object();
    if (source == Source::Epic) {
        const auto m = root["manifest"_L1].toObject();
        plan.downloadBytes = m["download_size"_L1].toInteger();
        plan.diskBytes = m["disk_size"_L1].toInteger();
        plan.version = m["build_version"_L1].toString();
        return plan;
    }
    if (source == Source::Amazon) {
        plan.downloadBytes = plan.diskBytes = root["download_size"_L1].toInteger(); // il negozio non comprime i file
        return plan;
    }
    // GOG: una parte comune a tutte le lingue ("*") più quella della lingua scelta.
    auto addSizes = [&](const QJsonObject &sizes, qint64 &download, qint64 &disk) {
        for (const QString &key : {u"*"_s, language}) {
            const auto part = sizes[key].toObject();
            download += part["download_size"_L1].toInteger();
            disk += part["disk_size"_L1].toInteger();
        }
    };
    addSizes(root["size"_L1].toObject(), plan.downloadBytes, plan.diskBytes);
    plan.downloadBytes += root["download_size"_L1].toInteger(); // la versione Linux non distingue le lingue
    plan.diskBytes += root["disk_size"_L1].toInteger();
    plan.version = root["buildId"_L1].toString();
    if (plan.version.isEmpty())
        plan.version = root["versionName"_L1].toString();
    plan.languages = strings(root["languages"_L1]);
    plan.languages.removeDuplicates();
    for (const auto &dlc : root["dlcs"_L1].toArray()) {
        plan.dlcs << dlc.toObject()["title"_L1].toString();
        addSizes(dlc.toObject()["size"_L1].toObject(), plan.dlcDownloadBytes, plan.dlcDiskBytes);
    }
    return plan;
}

QList<Licence> parseLicences(const QByteArray &json) {
    QList<Licence> out;
    for (const auto &value : QJsonDocument::fromJson(json).array()) {
        const auto o = value.toObject();
        const QString url = o["url"_L1].toString(), title = o["title"_L1].toString();
        out << Licence{title.isEmpty() ? url : title, url};
    }
    return out;
}

QString closestLanguage(const QStringList &available, const QString &wanted) {
    for (const QString &goal : {wanted, u"en"_s}) {
        for (const auto &code : available)
            if (code.compare(goal, Qt::CaseInsensitive) == 0)
                return code;
        for (const auto &code : available)
            if (code.section(u'-', 0, 0).compare(goal.section(u'-', 0, 0), Qt::CaseInsensitive) == 0)
                return code;
    }
    return available.value(0);
}

// ---------------------------------------------------------------- avvio

Game withStoreArguments(Game game) {
    if (const QString args = game.store["args"_L1].toString(); !args.isEmpty())
        game.arguments = game.arguments.isEmpty() ? args : args + u' ' + game.arguments;
    if (game.workingDir.isEmpty())
        game.workingDir = game.store["cwd"_L1].toString();
    return game;
}

std::optional<Game> withLaunchReply(Source source, Game game, const QByteArray &json) {
    const auto root = QJsonDocument::fromJson(json).object();
    const QString dir = root["game_directory"_L1].toString();
    QStringList args;
    QJsonObject environment;
    if (source == Source::Epic) {
        const QString exe = root["game_executable"_L1].toString();
        if (dir.isEmpty() || exe.isEmpty())
            return std::nullopt;
        game.program = resolveWindowsPath(dir, exe);
        args = strings(root["game_parameters"_L1]) + strings(root["user_parameters"_L1]) + strings(root["egl_parameters"_L1]);
        environment = root["environment"_L1].toObject();
        if (game.workingDir.isEmpty())
            game.workingDir = QFileInfo(game.program).absolutePath();
    } else {
        const auto command = root["command"_L1].toObject();
        const QString exe = command["instruction"_L1].toString();
        if (dir.isEmpty() || !exe.startsWith(dir + u'/'))
            return std::nullopt;
        game.program = resolveWindowsPath(dir, exe.mid(dir.size() + 1));
        args = strings(command["arguments"_L1]);
        environment = root["env"_L1].toObject();
        if (game.workingDir.isEmpty())
            game.workingDir = game.store["cwd"_L1].toString();
    }
    const QString mine = joinWords(args);
    game.arguments = game.arguments.isEmpty() ? mine : mine + u' ' + game.arguments;
    // Prima le variabili del negozio: quelle scritte dall'utente vengono dopo e vincono.
    QStringList lines;
    for (auto it = environment.begin(); it != environment.end(); ++it)
        lines << it.key() + u'=' + it.value().toString().simplified();
    lines << game.environment;
    game.environment = lines.join(u'\n');
    return game;
}

// ---------------------------------------------------------------- cartelle

QString folderName(const QString &title, const QString &fallback) {
    static const QRegularExpression unsafe(uR"re([\x00-\x1f\x7f/\\:*?"<>|]+)re"_s), edges(uR"re(^[\s.]+|[\s.]+$)re"_s);
    QString name = title;
    name.replace(unsafe, u" "_s);
    name = name.simplified().left(80).remove(edges);
    return name.isEmpty() ? QString(fallback).replace(unsafe, u"_"_s).remove(edges) : name;
}

QString freeFolder(const QString &base, const QString &title, const QString &gameId) {
    const QString name = folderName(title, gameId);
    for (int n = 1;; ++n) {
        const QString path = base + u'/' + (n == 1 ? name : u"%1 (%2)"_s.arg(name).arg(n));
        const QFileInfo info(path);
        // Anche un collegamento rotto occupa il nome.
        if ((!info.exists() && !info.isSymLink()) || ownsFolder(path, gameId) || (info.isDir() && !info.isSymLink() && QDir(path).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)))
            return path;
    }
}

bool markFolder(const QString &path, const QString &gameId) {
    return QDir().mkpath(path) && writeJson(path + QLatin1StringView(kMark), QJsonDocument(QJsonObject{{u"game"_s, gameId}}));
}

bool ownsFolder(const QString &path, const QString &gameId) {
    return !path.isEmpty() && !gameId.isEmpty() && readJson(path + QLatin1StringView(kMark)).object()["game"_L1].toString() == gameId;
}

bool removeOwnedFolder(const QString &path, const QString &gameId, const QString &home) {
    const QFileInfo info(path);
    if (!QDir::isAbsolutePath(path) || info.isSymLink() || !info.isDir() || !ownsFolder(path, gameId))
        return false;
    const QString real = info.canonicalFilePath(), realHome = QFileInfo(home).canonicalFilePath();
    // Mai la radice, la home o una cartella che le contiene, qualunque cosa dica il segno.
    if (real.count(u'/') < 2 || realHome == real || realHome.startsWith(real + u'/'))
        return false;
    // Il segno se ne va per ultimo: se qualcosa va storto a metà, si può ancora riprovare.
    bool ok = true;
    const auto all = QDir(real).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const auto &entry : all) {
        if (entry.fileName() == QLatin1StringView(kMark).mid(1))
            continue;
        const bool folder = entry.isDir() && !entry.isSymLink();
        ok = (folder ? QDir(entry.filePath()).removeRecursively() : QFile::remove(entry.filePath())) && ok;
    }
    return ok && releaseFolder(real, gameId);
}

bool releaseFolder(const QString &path, const QString &gameId) {
    if (ownsFolder(path, gameId))
        QFile::remove(path + QLatin1StringView(kMark));
    if (!QFileInfo::exists(path))
        return true;
    return QDir(path).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot) && QDir().rmdir(path);
}

QString resolveWindowsPath(const QString &base, const QString &relative) {
    QString path = base;
    for (const auto &part : QString(relative).replace(u'\\', u'/').split(u'/', Qt::SkipEmptyParts)) {
        if (part == u"." )
            continue;
        if (part != u".." && !QFileInfo::exists(path + u'/' + part)) {
            const auto names = QDir(path).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
            const auto it = std::find_if(names.cbegin(), names.cend(), [&](const QString &n) { return n.compare(part, Qt::CaseInsensitive) == 0; });
            path += u'/' + (it == names.cend() ? part : *it);
        } else {
            path += u'/' + part;
        }
    }
    return QDir::cleanPath(path);
}

} // namespace grafite
