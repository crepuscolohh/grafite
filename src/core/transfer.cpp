#include "core/transfer.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSet>
#include <QTemporaryDir>
#include <functional>

namespace grafite::transfer {
using namespace Qt::StringLiterals;
namespace {

// Solo le preferenze che hanno senso altrove.
const QStringList kSettings{u"theme"_s, u"language"_s, u"minimize"_s, u"onlineArt"_s, u"useSteam"_s, u"useMenu"_s, u"order"_s, u"view"_s, u"coverWidth"_s,
                            u"autoUpdate"_s, u"tint"_s, u"diaryAsk"_s, u"focus"_s, u"focusPower"_s, u"breakEvery"_s, u"arrivals"_s,
                            u"onlineInfo"_s, u"freeAlerts"_s, u"mergeTwins"_s, u"nightTheme"_s, u"nightFrom"_s, u"nightTo"_s, u"wishes"_s, u"goals"_s};

// Le cartelle del vecchio computer diventano quelle del nuovo: "~" è la Home, "@" i dati di Grafite.
QString unpack(const QString &path, const Places &p) {
    if (path.startsWith(u"@/")) return p.dataDir + path.mid(1);
    if (path.startsWith(u"~/")) return p.home + path.mid(1);
    return path;
}
QString compact(const QJsonObject &o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }

} // namespace

bool isMoved(const QString &setting) { return kSettings.contains(setting); }

QJsonValue mapStrings(const QJsonValue &v, const std::function<QString(const QString &)> &f) {
    if (v.isString()) return f(v.toString());
    if (v.isArray()) {
        QJsonArray out;
        for (const auto &x : v.toArray()) out << mapStrings(x, f);
        return out;
    }
    if (v.isObject()) {
        QJsonObject out = v.toObject();
        for (auto it = out.begin(); it != out.end(); ++it) it.value() = mapStrings(it.value(), f);
        return out;
    }
    return v;
}

QString tar(const QStringList &arguments) {
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(u"LC_ALL"_s, u"C.UTF-8"_s);
    env.remove(u"TAR_OPTIONS"_s);
    process.setProcessEnvironment(env);
    process.start(u"tar"_s, arguments);
    if (!process.waitForStarted() || !process.waitForFinished(-1) || process.exitStatus() != QProcess::NormalExit)
        return u"tar"_s;
    const QString said = QString::fromUtf8(process.readAll()).trimmed();
    return process.exitCode() == 0 ? QString() : said.isEmpty() ? u"tar"_s : said.section(u'\n', 0, 0);
}

Package open(const QString &file, const Places &p) {
    Package out;
    QDir().mkpath(p.dataDir);
    QTemporaryDir tmp(p.dataDir + u"/trasloco-XXXXXX"_s);
    if (!tmp.isValid()) {
        out.error = u"tar"_s;
        return out;
    }
    if (!tar({u"-xzf"_s, file, u"--force-local"_s, u"--no-same-owner"_s, u"--no-same-permissions"_s, u"-C"_s, tmp.path()}).isEmpty()) {
        out.error = u"format"_s;
        return out;
    }
    // Un file preparato apposta potrebbe contenere collegamenti ad altre cartelle: qui servono solo file veri.
    QStringList links;
    for (QDirIterator it(tmp.path(), QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories); it.hasNext();) {
        it.next();
        if (it.fileInfo().isSymLink() || (!it.fileInfo().isFile() && !it.fileInfo().isDir()))
            links << it.filePath();
    }
    for (const auto &l : links)
        QFile::remove(l);
    QFile json(tmp.filePath(u"library.json"_s));
    if (json.open(QIODevice::ReadOnly))
        out.library = QJsonDocument::fromJson(json.readAll()).object();
    const int version = out.library["grafite"_L1].toInt();
    if (version != kVersion || !out.library["games"_L1].isArray()) {
        out.error = version > kVersion ? u"newer"_s : u"format"_s;
        return out;
    }
    out.games = int(out.library["games"_L1].toArray().size());
    out.sessions = int(out.library["sessions"_L1].toArray().size());
    out.entries = int(out.library["diary"_L1].toArray().size());
    out.saves = int(QDir(tmp.filePath(u"saves"_s)).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size());
    out.madeAt = out.library["madeAt"_L1].toInteger();
    tmp.setAutoRemove(false);
    out.dir = tmp.path();
    return out;
}

void discard(const Package &package) {
    if (package.dir.contains(u"/trasloco-"_s))
        QDir(package.dir).removeRecursively();
}

bool adoptFiles(const Package &package, const Places &p) {
    bool ok = true;
    const std::pair<QString, QString> folders[] = {{u"art"_s, p.dataDir + u"/art"_s}, {u"themes"_s, p.dataDir + u"/themes"_s}, {u"i18n"_s, p.dataDir + u"/i18n"_s}, {u"saves"_s, p.savesDir}};
    for (const auto &[name, target] : folders) {
        const QString from = package.dir + u'/' + name;
        if (!QFileInfo(from).isDir())
            continue;
        QDir().mkpath(target);
        // -a conserva i collegamenti fisici fra una copia dei salvataggi e l'altra: non occupano spazio due volte.
        for (const auto &entry : QDir(from).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (QFileInfo::exists(target + u'/' + entry.fileName()))
                continue;
            if (QProcess::execute(u"cp"_s, {u"-a"_s, u"--"_s, entry.filePath(), target + u"/"_s}) != 0)
                ok = false;
        }
    }
    return ok;
}

Merged merge(Database &db, const QJsonObject &library, const Places &p, const CleanRules &cleanRules) {
    Merged out;
    QHash<QString, Game> here;
    for (const auto &g : db.games()) here.insert(g.id, g);
    db.atomically([&] {
        for (const auto &v : library["games"_L1].toArray()) {
            const auto o = v.toObject();
            auto text = [&](QLatin1String key) { return o[key].toString(); };
            Game g;
            g.id = text("id"_L1);
            const int source = o["source"_L1].toInt(-1), kind = o["kind"_L1].toInt(-1);
            if (g.id.isEmpty() || text("title"_L1).isEmpty() || source < 0 || source > int(Source::Amazon) || kind < 0 || kind > int(Kind::Rom))
                continue;
            g.source = Source(source);
            g.sourceId = text("sourceId"_L1);
            g.kind = Kind(kind);
            g.title = text("title"_L1);
            g.titleEdited = o["titleEdited"_L1].toBool();
            g = withProfile(g, {0, g.id, {}, o});
            auto image = [&](QLatin1String key) {
                const QString path = unpack(text(key), p);
                return QFileInfo::exists(path) ? path : QString();
            };
            g.cover = image("cover"_L1);
            g.hero = image("hero"_L1);
            g.icon = image("icon"_L1);
            g.artEdited = o["artEdited"_L1].toBool() && !g.cover.isEmpty();
            g.favorite = o["favorite"_L1].toBool();
            g.hidden = o["hidden"_L1].toBool();
            g.notes = text("notes"_L1);
            g.status = Status(qBound(0, o["status"_L1].toInt(), int(Status::Dropped)));
            g.statusAt = o["statusAt"_L1].toInteger();
            g.rating = qBound(0, o["rating"_L1].toInt(), 5);
            g.info = o["info"_L1].toObject();
            g.addedAt = o["addedAt"_L1].toInteger();
            g.lastPlayed = o["lastPlayed"_L1].toInteger();
            g.playSeconds = o["playSeconds"_L1].toInteger();
            g.terminal = o["terminal"_L1].toBool();
            g.store = o["store"_L1].toObject();
            g.availability = Availability::NotInstalled;
            if (g.source == Source::Manual) { // gli altri li ritrova la scansione, con le cartelle di questo computer
                g.program = unpack(text("program"_L1), p);
                g.workingDir = unpack(text("workingDir"_L1), p);
                g.installDir = unpack(text("installDir"_L1), p);
                g.prefix = unpack(text("prefix"_L1), p);
                g.sizeBytes = o["sizeBytes"_L1].toInteger();
                g.availability = QFileInfo::exists(g.program) ? Availability::Installed : Availability::Unavailable;
            }
            const auto known = here.constFind(g.id);
            if (known == here.cend()) {
                out.added += db.save(g);
                here.insert(g.id, g);
                continue;
            }
            // C'è già: si aggiunge quello che manca, senza togliere niente a quello che c'è.
            Game mine = *known;
            if (g.titleEdited && !mine.titleEdited) {
                mine.title = g.title;
                mine.titleEdited = true;
            }
            if (!mine.artEdited && !g.cover.isEmpty() && (g.artEdited || mine.cover.isEmpty())) {
                mine.cover = g.cover;
                mine.hero = g.hero.isEmpty() ? mine.hero : g.hero;
                mine.artEdited = g.artEdited;
            }
            mine.favorite = mine.favorite || g.favorite;
            if (g.statusAt > mine.statusAt) { // l'ultima parola è la più recente
                mine.status = g.status;
                mine.statusAt = g.statusAt;
            }
            if (!mine.rating) mine.rating = g.rating;
            if (mine.info.isEmpty()) mine.info = g.info;
            if (!g.notes.isEmpty() && !mine.notes.contains(g.notes))
                mine.notes += (mine.notes.isEmpty() ? QString() : u"\n\n"_s) + g.notes;
            if (g.addedAt && g.addedAt < mine.addedAt) mine.addedAt = g.addedAt;
            mine.lastPlayed = qMax(mine.lastPlayed, g.lastPlayed);
            mine.playSeconds = qMax(mine.playSeconds, g.playSeconds);
            if (mine.source != Source::Menu && launchSettings(mine) == launchSettings(Game{}))
                mine = withProfile(mine, {0, mine.id, {}, launchSettings(g)});
            out.updated += db.save(mine);
        }

        QSet<std::pair<QString, qint64>> sessions, entries;
        for (const auto &s : db.closedSessions()) sessions << std::pair{s.gameId, s.startedAt};
        for (const auto &v : library["sessions"_L1].toArray()) {
            const auto a = v.toArray();
            const PlaySession s{0, a[0].toString(), u"import"_s, a[1].toInteger(), a[2].toInteger(), false};
            if (here.contains(s.gameId) && s.startedAt > 0 && s.lastSeen >= s.startedAt && !sessions.contains({s.gameId, s.startedAt}))
                db.addSession(s);
        }
        for (const auto &e : db.diary()) entries << std::pair{e.gameId, e.writtenAt};
        for (const auto &v : library["diary"_L1].toArray()) {
            const auto a = v.toArray();
            const DiaryEntry e{0, a[0].toString(), a[1].toInteger(), a[2].toString()};
            if (here.contains(e.gameId) && !entries.contains({e.gameId, e.writtenAt}))
                db.addEntry(e);
        }
        QSet<std::pair<QString, QString>> profiles;
        for (const auto &x : db.profiles()) profiles << std::pair{x.gameId, x.name};
        for (const auto &v : library["profiles"_L1].toArray()) {
            const auto o = v.toObject();
            const Profile x{0, o["game"_L1].toString(), o["name"_L1].toString(), o["data"_L1].toObject()};
            if (here.contains(x.gameId) && !profiles.contains({x.gameId, x.name}))
                db.addProfile(x);
        }
        QHash<QString, qint64> collections;
        for (const auto &c : db.collections()) collections.insert(c.name.toCaseFolded(), c.id);
        for (const auto &v : library["collections"_L1].toArray()) {
            const auto o = v.toObject();
            const QString name = o["name"_L1].toString().trimmed();
            qint64 id = collections.value(name.toCaseFolded());
            if (!id) {
                id = db.createCollection(name).value_or(0);
                if (const auto rules = cleanRules(o["rules"_L1].toObject()); id && !rules.isEmpty())
                    db.setRules(id, rules);
            }
            for (const auto &game : o["games"_L1].toArray())
                if (id && here.contains(game.toString()))
                    db.setInCollection(game.toString(), id, true);
        }
        const auto settings = library["settings"_L1].toObject();
        const auto have = db.settings();
        for (auto it = settings.begin(); it != settings.end(); ++it) {
            if (it.key().startsWith(u"saves:") && !have.contains(it.key()))
                db.setSetting(it.key(), compact(mapStrings(it.value(), [&](const QString &s) { return unpack(s, p); }).toObject()));
            else if (isMoved(it.key()) && it.value().isString())
                db.setSetting(it.key(), it.value().toString());
        }
    });
    return out;
}

} // namespace grafite::transfer
