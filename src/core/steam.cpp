#include "core/steam.h"

#include "core/vdf.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QtEndian>
#include <cstring>

namespace grafite {
namespace {

// Legge i KeyValues binari di appinfo, tenendo solo appinfo/common/{name,type}.
class BinaryVdf {
public:
    BinaryVdf(const char *begin, const char *end, const QList<QByteArray> *keys) : p(begin), end(end), keys(keys) {}

    bool read(SteamAppInfo &out, int depth = 0, bool inCommon = false) {
        if (depth > 64)
            return false;
        while (p < end) {
            const char type = *p++;
            if (type == 8)
                return true;
            QByteArray key;
            if (!readKey(key))
                return false;
            switch (type) {
            case 0:
                if (!read(out, depth + 1, depth == 1 && key == "common"))
                    return false;
                break;
            case 1: {
                const char *stop = static_cast<const char *>(memchr(p, 0, end - p));
                if (!stop)
                    return false;
                if (inCommon && key == "name")
                    out.name = QString::fromUtf8(p, stop - p);
                else if (inCommon && key == "type")
                    out.type = QString::fromUtf8(p, stop - p).toLower();
                p = stop + 1;
                break;
            }
            case 2: case 3: case 4: case 6: p += 4; break;
            case 7: case 10: p += 8; break;
            default: return false;
            }
        }
        return depth == 0 && p == end;
    }

private:
    bool readKey(QByteArray &key) {
        if (keys) {
            if (end - p < 4)
                return false;
            const quint32 index = qFromLittleEndian<quint32>(p);
            p += 4;
            if (index >= quint32(keys->size()))
                return false;
            key = keys->at(index);
            return true;
        }
        const char *stop = static_cast<const char *>(memchr(p, 0, end - p));
        if (!stop)
            return false;
        key = QByteArray(p, stop - p);
        p = stop + 1;
        return true;
    }

    const char *p;
    const char *end;
    const QList<QByteArray> *keys;
};

quint32 u32(const QByteArray &d, qint64 at) {
    return at >= 0 && at + 4 <= d.size() ? qFromLittleEndian<quint32>(d.constData() + at) : 0;
}

QList<QByteArray> stringTable(const QByteArray &d, qint64 at, qint64 length, quint32 count) {
    QList<QByteArray> out;
    const qint64 stop = qMin<qint64>(d.size(), at + length);
    while (at < stop && quint32(out.size()) < count) {
        const qint64 zero = d.indexOf('\0', at);
        if (zero < 0 || zero >= stop)
            break;
        out << d.mid(at, zero - at);
        at = zero + 1;
    }
    return out;
}

// Il file unico appinfo.vdf usato per anni: versioni 0x27, 0x28 e 0x29 (che ha aggiunto la tabella delle chiavi).
void readClassicAppInfo(const QByteArray &d, QHash<QString, SteamAppInfo> &out) {
    const quint32 version = u32(d, 0) & 0xff;
    if ((u32(d, 0) >> 8) != 0x075644 || version < 0x27 || version > 0x29)
        return;
    QList<QByteArray> keys;
    qint64 at = 8;
    if (version == 0x29) {
        if (d.size() < 16)
            return;
        const qint64 table = qFromLittleEndian<qint64>(d.constData() + 8);
        if (table < 16 || table + 4 > d.size())
            return;
        keys = stringTable(d, table + 4, d.size(), u32(d, table));
        at = 16;
    }
    const int header = version == 0x27 ? 40 : 60; // tra il campo size e i dati
    while (at + 8 <= d.size()) {
        const quint32 appId = u32(d, at);
        const qint64 size = u32(d, at + 4);
        if (!appId)
            break;
        const qint64 begin = at + 8 + header, stop = at + 8 + size;
        if (begin > stop || stop > d.size())
            break;
        SteamAppInfo info;
        if (BinaryVdf(d.constData() + begin, d.constData() + stop, version == 0x29 ? &keys : nullptr).read(info))
            out.insert(QString::number(appId), info);
        at = stop;
    }
}

// I client più recenti lo dividono in appinfo/appinfo_XX.vdf, versione 0x2a:
//   u32 magic, universe, shard, shards, apps, indexBytes, keyCount, keyBytes, dataBytes, checksum[2]
//   indice: per ogni app u32 id, offset, size, extra, poi altri `extra` byte
//   tabella delle chiavi, poi per ogni app un hash di 20 byte e i KeyValues binari.
void readShardedAppInfo(const QByteArray &d, QHash<QString, SteamAppInfo> &out) {
    constexpr qint64 kHeader = 44;
    if (d.size() < kHeader || u32(d, 0) != 0x0756442a)
        return;
    const quint32 apps = u32(d, 16);
    const qint64 indexBytes = u32(d, 20), keyBytes = u32(d, 28);
    const qint64 data = kHeader + indexBytes + keyBytes;
    if (data > d.size())
        return;
    const auto keys = stringTable(d, kHeader + indexBytes, keyBytes, u32(d, 24));
    qint64 at = kHeader;
    for (quint32 i = 0; i < apps && at + 16 <= kHeader + indexBytes; ++i) {
        const qint64 begin = data + u32(d, at + 4) + 20, stop = data + u32(d, at + 4) + u32(d, at + 8);
        if (begin <= stop && stop <= d.size()) {
            SteamAppInfo info;
            if (BinaryVdf(d.constData() + begin, d.constData() + stop, &keys).read(info))
                out.insert(QString::number(u32(d, at)), info);
        }
        at += 16 + qint64(u32(d, at + 12));
    }
}

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool isTool(const QString &appId, const QString &name, const SteamAppInfo &info) {
    if (!info.type.isEmpty())
        return info.type != u"game" && info.type != u"demo" && info.type != u"application" && info.type != u"mod" &&
               info.type != u"beta";
    return appId == u"228980" || name.startsWith(u"Proton ") || name.startsWith(u"Steam Linux Runtime") ||
           name.startsWith(u"Steamworks Common");
}

QString userConfigDir(const QString &root) {
    const QDir userdata(root + QStringLiteral("/userdata"));
    // Preferisce l'account che Steam segna come più recente.
    if (const auto users = parseVdfFile(root + QStringLiteral("/config/loginusers.vdf"))) {
        if (const auto *list = users->child(u"users")) {
            for (const auto &user : list->children) {
                const quint64 account = user.key.toULongLong() & 0xffffffffULL;
                const QString dir = userdata.filePath(QString::number(account));
                if (user.text(u"MostRecent") == u"1" && QFileInfo::exists(dir))
                    return dir;
            }
        }
    }
    QString best;
    QDateTime newest;
    for (const auto &dir : userdata.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QFileInfo config(dir.filePath() + QStringLiteral("/config/localconfig.vdf"));
        if (config.exists() && (best.isEmpty() || config.lastModified() > newest)) {
            best = dir.filePath();
            newest = config.lastModified();
        }
    }
    return best;
}

} // namespace

QString steamGameId(const QString &appId) { return QStringLiteral("steam:") + appId; }

QList<SteamInstall> findSteamInstalls(const QString &home) {
    const QString flatpak = home + QStringLiteral("/.var/app/com.valvesoftware.Steam");
    const QString snap = home + QStringLiteral("/snap/steam/common");
    const QStringList flatpakCommand{QStringLiteral("flatpak"), QStringLiteral("run"), QStringLiteral("com.valvesoftware.Steam")};
    const QStringList snapCommand{QStringLiteral("snap"), QStringLiteral("run"), QStringLiteral("steam")};
    const QStringList native{QStringLiteral("steam")};
    const QList<SteamInstall> candidates{
        {home + QStringLiteral("/.steam/debian-installation"), QStringLiteral("Steam"), native},
        {home + QStringLiteral("/.steam/root"), QStringLiteral("Steam"), native},
        {home + QStringLiteral("/.steam/steam"), QStringLiteral("Steam"), native},
        {home + QStringLiteral("/.local/share/Steam"), QStringLiteral("Steam"), native},
        {flatpak + QStringLiteral("/.local/share/Steam"), QStringLiteral("Steam (Flatpak)"), flatpakCommand},
        {flatpak + QStringLiteral("/data/Steam"), QStringLiteral("Steam (Flatpak)"), flatpakCommand},
        {snap + QStringLiteral("/.local/share/Steam"), QStringLiteral("Steam (Snap)"), snapCommand},
    };
    QList<SteamInstall> out;
    QSet<QString> seen;
    for (auto c : candidates) {
        const QString real = QFileInfo(c.root).canonicalFilePath();
        if (real.isEmpty() || seen.contains(real) || !QFileInfo::exists(real + QStringLiteral("/steamapps")))
            continue;
        seen << real;
        c.root = real;
        out << c;
    }
    return out;
}

QList<SteamLibrary> steamLibraries(const QString &root) {
    auto vdf = parseVdfFile(root + QStringLiteral("/steamapps/libraryfolders.vdf"));
    if (!vdf)
        vdf = parseVdfFile(root + QStringLiteral("/config/libraryfolders.vdf"));
    QList<SteamLibrary> out;
    QSet<QString> seen;
    auto add = [&](const QString &path, const VdfNode *apps) {
        const QString real = QFileInfo(path).canonicalFilePath();
        const QString key = real.isEmpty() ? QDir::cleanPath(path) : real;
        if (seen.contains(key))
            return;
        seen << key;
        SteamLibrary lib{QDir::cleanPath(path), QFileInfo::exists(path + QStringLiteral("/steamapps")), {}};
        if (apps)
            for (const auto &a : apps->children)
                lib.appIds << a.key;
        out << lib;
    };
    if (vdf) {
        if (const auto *folders = vdf->child(u"libraryfolders")) {
            for (const auto &f : folders->children) {
                bool number = false;
                f.key.toInt(&number);
                if (!number)
                    continue;
                if (f.isObject && !f.text(u"path").isEmpty())
                    add(f.text(u"path"), f.child(u"apps"));
                else if (!f.isObject) // formato usato prima del 2021
                    add(f.value, nullptr);
            }
        }
    }
    add(root, nullptr);
    return out;
}

QHash<QString, SteamAppInfo> steamAppInfo(const QString &root) {
    QHash<QString, SteamAppInfo> out;
    readClassicAppInfo(readFile(root + QStringLiteral("/appcache/appinfo.vdf")), out);
    const QDir shards(root + QStringLiteral("/appcache/appinfo"));
    for (const auto &f : shards.entryInfoList({QStringLiteral("appinfo_*.vdf")}, QDir::Files))
        readShardedAppInfo(readFile(f.filePath()), out);
    return out;
}

QHash<QString, SteamPlayInfo> steamPlayInfo(const QString &root) {
    QHash<QString, SteamPlayInfo> out;
    const QString dir = userConfigDir(root);
    if (dir.isEmpty())
        return out;
    const auto config = parseVdfFile(dir + QStringLiteral("/config/localconfig.vdf"));
    if (!config)
        return out;
    const auto *apps = config->path({u"UserLocalConfigStore", u"Software", u"Valve", u"Steam", u"apps"});
    if (!apps)
        return out;
    for (const auto &a : apps->children) {
        const SteamPlayInfo info{a.text(u"Playtime").toLongLong() * 60, a.text(u"LastPlayed").toLongLong()};
        if (info.seconds > 0 || info.lastPlayed > 0)
            out.insert(a.key, info);
    }
    return out;
}

void applySteamArtwork(const QString &root, Game &game) {
    const QString cache = root + QStringLiteral("/appcache/librarycache/");
    const QString id = game.sourceId;
    // I client più vecchi usano file singoli: librarycache/<appid>_library_600x900.jpg
    auto flat = [&](const QString &name) {
        const QString path = cache + id + u'_' + name;
        return QFileInfo::exists(path) ? path : QString();
    };
    game.cover = flat(QStringLiteral("library_600x900.jpg"));
    game.hero = flat(QStringLiteral("library_hero.jpg"));
    game.icon = flat(QStringLiteral("icon.jpg"));
    // I più recenti una cartella per gioco, con alcuni file un livello sotto, in cartelle con nome hash.
    QDirIterator it(cache + id, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString name = it.fileName();
        if (name == u"library_600x900.jpg" || name == u"library_capsule.jpg")
            game.cover = path;
        else if (name == u"library_hero.jpg")
            game.hero = path;
        else if (name.size() == 44 && name.endsWith(u".jpg")) // <sha1>.jpg è l'icona piccola
            game.icon = path;
    }
}

QList<Game> scanSteam(const SteamInstall &install) {
    const auto info = steamAppInfo(install.root);
    const auto play = steamPlayInfo(install.root);
    QList<Game> out;
    QSet<QString> seen;

    auto add = [&](const QString &appId, const QString &name, Availability availability, const QString &dir, qint64 size) {
        // Su un disco scollegato il nome può mancare; la voce dice comunque a mergeScan() che il gioco esiste.
        const bool nameless = name.isEmpty() && availability != Availability::Unavailable;
        if (appId.isEmpty() || nameless || seen.contains(appId) || isTool(appId, name, info.value(appId)))
            return;
        seen << appId;
        Game g;
        g.id = steamGameId(appId);
        g.source = Source::Steam;
        g.sourceId = appId;
        g.kind = Kind::Steam;
        g.title = name;
        g.program = install.root;
        g.availability = availability;
        g.installDir = dir;
        g.sizeBytes = size;
        g.playSeconds = play.value(appId).seconds;
        g.lastPlayed = play.value(appId).lastPlayed;
        applySteamArtwork(install.root, g);
        out << g;
    };

    const auto libraries = steamLibraries(install.root);
    for (const auto &lib : libraries) {
        const QDir apps(lib.path + QStringLiteral("/steamapps"));
        for (const auto &file : apps.entryInfoList({QStringLiteral("appmanifest_*.acf")}, QDir::Files)) {
            const auto acf = parseVdfFile(file.filePath());
            const auto *state = acf ? acf->child(u"AppState") : nullptr;
            if (!state)
                continue;
            // Il bit 4 vuol dire "installato del tutto"; durante il primo download non c'è.
            const bool installed = state->text(u"StateFlags").toInt() & 4;
            add(state->text(u"appid"), state->text(u"name"),
                installed ? Availability::Installed : Availability::NotInstalled,
                apps.filePath(QStringLiteral("common/") + state->text(u"installdir")),
                state->text(u"SizeOnDisk").toLongLong());
        }
    }
    for (const auto &lib : libraries)
        if (!lib.mounted)
            for (const auto &appId : lib.appIds)
                add(appId, info.value(appId).name, Availability::Unavailable, {}, 0);
    for (auto it = play.cbegin(); it != play.cend(); ++it)
        if (!info.value(it.key()).type.isEmpty())
            add(it.key(), info.value(it.key()).name, Availability::NotInstalled, {}, 0);
    return out;
}

} // namespace grafite
