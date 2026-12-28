#include "core/otherlaunchers.h"

#include "core/importer.h"
#include "core/shellwords.h"
#include "core/stores.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
QJsonObject readObject(const QString &path) { return QJsonDocument::fromJson(readFile(path)).object(); }

QString firstDir(const QStringList &dirs) {
    for (const auto &d : dirs)
        if (QFileInfo(d).isDir())
            return d;
    return {};
}

QString expand(QString path, const QString &home) {
    if (path.startsWith(u"~/"))
        path = home + path.mid(1);
    return path;
}

// Un gioco nuovo della libreria, se il suo file c'è davvero.
std::optional<Game> make(const QString &title, const QString &program, Kind kind) {
    if (program.isEmpty() || !QFileInfo(program).isFile())
        return std::nullopt;
    Game g;
    g.id = u"manual:"_s + QUuid::createUuid().toString(QUuid::WithoutBraces);
    g.source = Source::Manual;
    g.sourceId = g.id.mid(7);
    g.kind = kind;
    g.title = title.trimmed().isEmpty() ? titleFromPath(program) : title.trimmed();
    g.program = QFileInfo(program).absoluteFilePath();
    g.installDir = QFileInfo(program).absolutePath();
    return g;
}

Kind kindOf(const QString &program, Kind otherwise) {
    const FileType type = detectFile(program);
    return type == FileType::Windows ? Kind::Windows : type == FileType::Rom ? Kind::Rom : otherwise;
}

ForeignLibrary lutris(const QString &home) {
    ForeignLibrary out{u"Lutris"_s, {}, 0};
    const QString flatpak = home + u"/.var/app/net.lutris.Lutris"_s;
    const QString data = firstDir({home + u"/.local/share/lutris"_s, flatpak + u"/data/lutris"_s});
    if (data.isEmpty() || !QFileInfo::exists(data + u"/pga.db"_s))
        return out;
    const QStringList configs{data + u"/games/"_s, home + u"/.config/lutris/games/"_s, flatpak + u"/config/lutris/games/"_s};
    // Si legge una copia: aprire l'originale potrebbe scriverci accanto, e Lutris potrebbe essere aperto.
    QTemporaryDir tmp;
    for (const char *suffix : {"", "-wal", "-shm"})
        QFile::copy(data + u"/pga.db"_s + QLatin1String(suffix), tmp.filePath(u"pga.db"_s) + QLatin1String(suffix));
    const QString connection = QUuid::createUuid().toString();
    {
        auto db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
        db.setDatabaseName(tmp.filePath(u"pga.db"_s));
        QSqlQuery q(db);
        if (db.open() && q.exec(u"SELECT name, runner, configpath, playtime, lastplayed FROM games WHERE installed = 1 ORDER BY name"_s)) {
            while (q.next()) {
                const QString runner = q.value(1).toString(), config = q.value(2).toString();
                if (runner == u"steam")
                    continue; // lo trova già Grafite
                QString path;
                for (const auto &dir : configs)
                    if (path.isEmpty() && QFileInfo::exists(dir + config + u".yml"_s))
                        path = dir + config + u".yml"_s;
                const VdfNode yaml = parseSimpleYaml(QString::fromUtf8(readFile(path)));
                const VdfNode *game = yaml.child(u"game");
                auto text = [&](QStringView key) { return game ? expand(game->text(key), home) : QString(); };
                QString program = text(u"exe");
                if (program.isEmpty())
                    program = text(u"main_file"); // un emulatore: conta la ROM
                const QString prefix = text(u"prefix");
                if (!QDir::isAbsolutePath(program) && !program.isEmpty())
                    program = QDir(prefix.isEmpty() ? text(u"working_dir") : prefix).filePath(program);
                auto g = make(q.value(0).toString(), program, runner == u"wine" ? Kind::Windows : kindOf(program, Kind::Native));
                if (!g) {
                    ++out.left;
                    continue;
                }
                g->arguments = text(u"args");
                g->workingDir = text(u"working_dir");
                if (g->kind == Kind::Windows)
                    g->prefix = prefix;
                if (const VdfNode *system = yaml.child(u"system"))
                    if (const VdfNode *env = system->child(u"env"))
                        for (const auto &v : env->children)
                            g->environment += (g->environment.isEmpty() ? QString() : u"\n"_s) + v.key + u'=' + v.value;
                g->playSeconds = qint64(q.value(3).toDouble() * 3600);
                g->lastPlayed = q.value(4).toLongLong();
                out.games << *g;
            }
        }
        q.finish();
        db.close();
    }
    QSqlDatabase::removeDatabase(connection);
    return out;
}

ForeignLibrary heroic(const QString &home) {
    ForeignLibrary out{u"Heroic"_s, {}, 0};
    const QString dir = firstDir({home + u"/.config/heroic"_s, home + u"/.var/app/com.heroicgameslauncher.hgl/config/heroic"_s});
    if (dir.isEmpty())
        return out;
    const auto times = readObject(dir + u"/store/timestamp.json"_s);
    auto finish = [&](Game g, const QString &id) {
        const auto config = readObject(dir + u"/GamesConfig/"_s + id + u".json"_s)[id].toObject();
        if (g.kind == Kind::Windows)
            g.prefix = expand(config["winePrefix"_L1].toString(), home);
        g.arguments = config["launcherArgs"_L1].toString();
        const auto t = times[id].toObject();
        g.playSeconds = qint64(t["totalPlayed"_L1].toDouble() * 60);
        g.lastPlayed = QDateTime::fromString(t["lastPlayed"_L1].toString(), Qt::ISODate).toSecsSinceEpoch();
        if (g.lastPlayed < 0) g.lastPlayed = 0;
        out.games << g;
    };
    for (const auto &v : readObject(dir + u"/sideload_apps/library.json"_s)["games"_L1].toArray()) {
        const auto o = v.toObject();
        const auto install = o["install"_L1].toObject();
        const QString program = install["executable"_L1].toString();
        const bool windows = install["platform"_L1].toString().toLower().startsWith(u"win");
        if (auto g = make(o["title"_L1].toString(), program, windows ? Kind::Windows : Kind::Native))
            finish(*g, o["app_name"_L1].toString());
        else
            ++out.left;
    }
    // I giochi di GOG partono senza il loro negozio: il programma da avviare è scritto nella loro cartella.
    QHash<QString, QString> titles;
    for (const auto &v : readObject(dir + u"/store_cache/gog_library.json"_s)["games"_L1].toArray())
        titles.insert(v.toObject()["app_name"_L1].toString(), v.toObject()["title"_L1].toString());
    for (const auto &v : readObject(dir + u"/gog_store/installed.json"_s)["installed"_L1].toArray()) {
        const auto o = v.toObject();
        const QString id = o["appName"_L1].toString(), path = o["install_path"_L1].toString();
        if (o["is_dlc"_L1].toBool())
            continue;
        QString program;
        Kind kind = Kind::Windows;
        const auto info = readObject(path + u"/goggame-%1.info"_s.arg(id));
        for (const auto &task : info["playTasks"_L1].toArray())
            if (const auto t = task.toObject(); t["isPrimary"_L1].toBool())
                program = resolveWindowsPath(path, t["path"_L1].toString());
        if (program.isEmpty() && QFileInfo::exists(path + u"/start.sh"_s)) {
            program = path + u"/start.sh"_s;
            kind = Kind::Native;
        }
        const QString title = titles.value(id, info["name"_L1].toString(QFileInfo(path).fileName()));
        if (auto g = make(title, program, kind)) {
            g->installDir = path;
            finish(*g, id);
        } else {
            ++out.left;
        }
    }
    // Quelli di Epic e di Amazon chiedono il loro negozio all'avvio: in Grafite si collega quello.
    out.left += int(readObject(dir + u"/legendaryConfig/legendary/installed.json"_s).size());
    out.left += int(QJsonDocument::fromJson(readFile(dir + u"/nile_config/nile/installed.json"_s)).array().size());
    return out;
}

ForeignLibrary bottles(const QString &home) {
    ForeignLibrary out{u"Bottles"_s, {}, 0};
    for (const QString &base : {home + u"/.local/share/bottles/bottles"_s, home + u"/.var/app/com.usebottles.bottles/data/bottles/bottles"_s})
        for (const auto &bottle : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const VdfNode yaml = parseSimpleYaml(QString::fromUtf8(readFile(bottle.filePath() + u"/bottle.yml"_s)));
            const VdfNode *programs = yaml.child(u"External_Programs");
            if (!programs)
                continue;
            for (const auto &p : programs->children) {
                if (p.text(u"removed") == u"true")
                    continue;
                auto g = make(p.text(u"name", p.key), p.text(u"path"), Kind::Windows);
                if (!g) {
                    ++out.left;
                    continue;
                }
                g->prefix = bottle.filePath();
                g->arguments = p.text(u"arguments");
                g->workingDir = p.text(u"folder");
                out.games << *g;
            }
        }
    return out;
}

// I giochi non di Steam aggiunti a mano dentro Steam.
ForeignLibrary steamShortcuts(const QStringList &roots) {
    ForeignLibrary out{u"Steam"_s, {}, 0};
    for (const auto &root : roots)
        for (const auto &user : QDir(root + u"/userdata"_s).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const auto vdf = parseBinaryVdfFile(user.filePath() + u"/config/shortcuts.vdf"_s);
            const VdfNode *list = vdf ? vdf->child(u"shortcuts") : nullptr;
            if (!list)
                continue;
            for (const auto &s : list->children) {
                const QStringList words = splitWords(s.text(u"Exe"));
                const QString program = words.isEmpty() ? QString() : words.first();
                auto g = make(s.text(u"AppName"), program, kindOf(program, Kind::Native));
                if (!g || QFileInfo(program).fileName() == u"grafite") {
                    out.left += !g;
                    continue;
                }
                QString options = s.text(u"LaunchOptions");
                options.contains(u"%command%") ? g->launchOptions = options : g->arguments = options;
                g->workingDir = splitWords(s.text(u"StartDir")).value(0);
                g->lastPlayed = s.text(u"LastPlayTime").toLongLong();
                out.games << *g;
            }
        }
    return out;
}

} // namespace

VdfNode parseSimpleYaml(const QString &text) {
    VdfNode root;
    root.isObject = true;
    std::vector<std::pair<int, VdfNode *>> open{{-1, &root}};
    int skip = -1; // dentro un testo su più righe, che qui non serve
    for (const QString &line : text.split(u'\n')) {
        const QString body = line.trimmed();
        if (body.isEmpty() || body.startsWith(u'#') || body == u"---")
            continue;
        int indent = 0;
        while (indent < line.size() && line[indent] == u' ')
            ++indent;
        if (skip >= 0 && indent > skip)
            continue;
        skip = -1;
        if (body.startsWith(u"- "))
            continue;
        qsizetype colon = body.indexOf(u": ");
        if (colon < 0 && body.endsWith(u':'))
            colon = body.size() - 1;
        if (colon <= 0)
            continue;
        auto unquoted = [](QString s) {
            s = s.trimmed();
            if (s.size() >= 2 && s.front() == u'\'' && s.back() == u'\'')
                return s.mid(1, s.size() - 2).replace(u"''"_s, u"'"_s);
            if (s.size() >= 2 && s.front() == u'"' && s.back() == u'"')
                return s.mid(1, s.size() - 2).replace(u"\\\""_s, u"\""_s).replace(u"\\\\"_s, u"\\"_s);
            return s;
        };
        VdfNode node;
        node.key = unquoted(body.left(colon));
        node.value = unquoted(body.mid(colon + 1));
        if (node.value.startsWith(u'|') || node.value.startsWith(u'>')) {
            skip = indent;
            node.value.clear();
        }
        if (node.value == u"{}" || node.value == u"[]" || node.value == u"null")
            node.value.clear();
        while (open.back().first >= indent)
            open.pop_back();
        VdfNode *parent = open.back().second;
        parent->isObject = true;
        parent->children.push_back(std::move(node));
        open.emplace_back(indent, &parent->children.back());
    }
    return root;
}

QList<ForeignLibrary> findForeignLibraries(const QString &home, const QStringList &steamRoots) {
    QList<ForeignLibrary> out;
    for (auto &library : {lutris(home), heroic(home), bottles(home), steamShortcuts(steamRoots)})
        if (!library.games.isEmpty() || library.left)
            out << library;
    return out;
}

} // namespace grafite
