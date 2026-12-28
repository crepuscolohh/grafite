#include "core/database.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace grafite {
namespace {

const char *const kColumns =
    "id, source, source_id, kind, title, title_edited, program, arguments, working_dir, install_dir, size_bytes, "
    "availability, runner, prefix, environment, launch_options, gamemode, mangohud, gamescope, gamescope_args, "
    "terminal, cover, hero, icon, art_edited, favorite, hidden, notes, added_at, last_played, play_seconds, "
    "version, latest, store, gpu, fps_limit, before_run, after_run, status, status_at, rating, info";

Game readGame(const QSqlQuery &q) {
    Game g;
    int i = 0;
    auto s = [&] { return q.value(i++).toString(); };
    auto n = [&] { return q.value(i++).toLongLong(); };
    g.id = s();
    g.source = static_cast<Source>(n());
    g.sourceId = s();
    g.kind = static_cast<Kind>(n());
    g.title = s();
    g.titleEdited = n();
    g.program = s();
    g.arguments = s();
    g.workingDir = s();
    g.installDir = s();
    g.sizeBytes = n();
    g.availability = static_cast<Availability>(n());
    g.runner = s();
    g.prefix = s();
    g.environment = s();
    g.launchOptions = s();
    g.gamemode = n();
    g.mangohud = n();
    g.gamescope = n();
    g.gamescopeArgs = s();
    g.terminal = n();
    g.cover = s();
    g.hero = s();
    g.icon = s();
    g.artEdited = n();
    g.favorite = n();
    g.hidden = n();
    g.notes = s();
    g.addedAt = n();
    g.lastPlayed = n();
    g.playSeconds = n();
    g.version = s();
    g.latest = s();
    g.store = QJsonDocument::fromJson(s().toUtf8()).object();
    g.gpu = s();
    g.fpsLimit = int(n());
    g.beforeRun = s();
    g.afterRun = s();
    g.status = static_cast<Status>(qBound(0, int(n()), int(Status::Dropped)));
    g.statusAt = n();
    g.rating = int(n());
    g.info = QJsonDocument::fromJson(s().toUtf8()).object();
    return g;
}

// Le stringhe nulle violerebbero le colonne NOT NULL.
QVariant str(const QString &s) { return s.isNull() ? QStringLiteral("") : s; }

QJsonObject object(const QVariant &text) { return QJsonDocument::fromJson(text.toString().toUtf8()).object(); }
QString text(const QJsonObject &o) { return o.isEmpty() ? QStringLiteral("") : QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }

// Nessuno l'ha mai giocato né modificato: toglierlo non fa perdere niente.
bool untouched(const Game &g, const QHash<QString, QList<qint64>> &inCollection) {
    return !g.playSeconds && !g.favorite && !g.hidden && !g.titleEdited && !g.artEdited && g.notes.isEmpty() && g.status == Status::None && !g.rating && !inCollection.contains(g.id);
}

} // namespace

Database::Database(const QString &path) : m_connection(QUuid::createUuid().toString()) {
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return;
    }
    run(QStringLiteral("PRAGMA foreign_keys = ON"));
    run(QStringLiteral("PRAGMA journal_mode = WAL"));
    m_open = migrate();
}

Database::~Database() {
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(m_connection);
}

bool Database::run(const QString &sql, const QVariantList &values) {
    QSqlQuery q(m_db);
    if (!q.prepare(sql)) {
        m_error = q.lastError().text();
        return false;
    }
    for (const auto &v : values)
        q.addBindValue(v);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::migrate() {
    QSqlQuery q(m_db);
    int version = q.exec(QStringLiteral("PRAGMA user_version")) && q.next() ? q.value(0).toInt() : -1;
    q.finish();
    if (version < 0)
        return false;
    if (version > 4) {
        m_error = QStringLiteral("The library was created by a newer version of Grafite.");
        return false;
    }
    // Ogni gruppo porta il database alla versione successiva, senza toccare ciò che contiene.
    const QList<QList<const char *>> steps{{
        "CREATE TABLE games (id TEXT PRIMARY KEY, source INTEGER NOT NULL, source_id TEXT NOT NULL, kind INTEGER NOT NULL, "
        "title TEXT NOT NULL, title_edited INTEGER NOT NULL, program TEXT NOT NULL, arguments TEXT NOT NULL, "
        "working_dir TEXT NOT NULL, install_dir TEXT NOT NULL, size_bytes INTEGER NOT NULL, availability INTEGER NOT NULL, "
        "runner TEXT NOT NULL, prefix TEXT NOT NULL, environment TEXT NOT NULL, launch_options TEXT NOT NULL, "
        "gamemode INTEGER NOT NULL, mangohud INTEGER NOT NULL, gamescope INTEGER NOT NULL, gamescope_args TEXT NOT NULL, "
        "terminal INTEGER NOT NULL, cover TEXT NOT NULL, hero TEXT NOT NULL, icon TEXT NOT NULL, art_edited INTEGER NOT NULL, "
        "favorite INTEGER NOT NULL, hidden INTEGER NOT NULL, notes TEXT NOT NULL, added_at INTEGER NOT NULL, "
        "last_played INTEGER NOT NULL, play_seconds INTEGER NOT NULL)",
        "CREATE TABLE ignored (source INTEGER NOT NULL, source_id TEXT NOT NULL, PRIMARY KEY (source, source_id))",
        "CREATE TABLE collections (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE COLLATE NOCASE)",
        "CREATE TABLE collection_games (collection_id INTEGER NOT NULL REFERENCES collections(id) ON DELETE CASCADE, "
        "game_id TEXT NOT NULL REFERENCES games(id) ON DELETE CASCADE, PRIMARY KEY (collection_id, game_id))",
        "CREATE TABLE sessions (id INTEGER PRIMARY KEY, game_id TEXT NOT NULL REFERENCES games(id) ON DELETE CASCADE, "
        "marker TEXT NOT NULL, started_at INTEGER NOT NULL, last_seen INTEGER NOT NULL, open INTEGER NOT NULL)",
        "CREATE INDEX sessions_by_game ON sessions (game_id, started_at)",
        "CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
        "PRAGMA user_version = 1",
    }, {
        "ALTER TABLE games ADD COLUMN version TEXT NOT NULL DEFAULT ''",
        "ALTER TABLE games ADD COLUMN latest TEXT NOT NULL DEFAULT ''",
        "ALTER TABLE games ADD COLUMN store TEXT NOT NULL DEFAULT ''",
        "PRAGMA user_version = 2",
    }, {
        "ALTER TABLE collections ADD COLUMN rules TEXT NOT NULL DEFAULT ''",
        "CREATE TABLE profiles (id INTEGER PRIMARY KEY, game_id TEXT NOT NULL REFERENCES games(id) ON DELETE CASCADE, "
        "name TEXT NOT NULL, data TEXT NOT NULL)",
        "CREATE TABLE diary (id INTEGER PRIMARY KEY, game_id TEXT NOT NULL REFERENCES games(id) ON DELETE CASCADE, "
        "written_at INTEGER NOT NULL, text TEXT NOT NULL)",
        "CREATE TABLE shots (path TEXT PRIMARY KEY, game_id TEXT NOT NULL REFERENCES games(id) ON DELETE CASCADE, "
        "taken_at INTEGER NOT NULL)",
        "PRAGMA user_version = 3",
    }, {
        "ALTER TABLE games ADD COLUMN gpu TEXT NOT NULL DEFAULT ''",
        "ALTER TABLE games ADD COLUMN fps_limit INTEGER NOT NULL DEFAULT 0",
        "ALTER TABLE games ADD COLUMN before_run TEXT NOT NULL DEFAULT ''",
        "ALTER TABLE games ADD COLUMN after_run TEXT NOT NULL DEFAULT ''",
        "ALTER TABLE games ADD COLUMN status INTEGER NOT NULL DEFAULT 0",
        "ALTER TABLE games ADD COLUMN status_at INTEGER NOT NULL DEFAULT 0",
        "ALTER TABLE games ADD COLUMN rating INTEGER NOT NULL DEFAULT 0",
        "ALTER TABLE games ADD COLUMN info TEXT NOT NULL DEFAULT ''",
        "PRAGMA user_version = 4",
    }};
    for (qsizetype i = version; i < steps.size(); ++i) {
        m_db.transaction();
        for (const char *sql : steps[i])
            if (!run(QString::fromLatin1(sql))) {
                m_db.rollback();
                return false;
            }
        if (!m_db.commit())
            return false;
    }
    return true;
}

QList<Game> Database::games() {
    QList<Game> out;
    QSqlQuery q(m_db);
    q.setForwardOnly(true);
    if (q.exec(QStringLiteral("SELECT %1 FROM games").arg(QLatin1String(kColumns))))
        while (q.next())
            out << readGame(q);
    return out;
}

std::optional<Game> Database::game(const QString &id) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT %1 FROM games WHERE id = ?").arg(QLatin1String(kColumns)));
    q.addBindValue(id);
    if (q.exec() && q.next())
        return readGame(q);
    return std::nullopt;
}

bool Database::save(const Game &g) {
    const QStringList columns = QString::fromLatin1(kColumns).split(QStringLiteral(", "));
    QStringList marks(columns.size(), QStringLiteral("?")), updates;
    for (const auto &c : columns.mid(1))
        updates << c + QStringLiteral(" = excluded.") + c;
    // Upsert e non REPLACE: sostituire la riga cancellerebbe a cascata partite e collezioni.
    return run(QStringLiteral("INSERT INTO games (%1) VALUES (%2) ON CONFLICT (id) DO UPDATE SET %3")
                   .arg(QLatin1String(kColumns), marks.join(u','), updates.join(QStringLiteral(", "))),
               {str(g.id), int(g.source), str(g.sourceId), int(g.kind), str(g.title), g.titleEdited, str(g.program),
                str(g.arguments), str(g.workingDir), str(g.installDir), g.sizeBytes, int(g.availability), str(g.runner),
                str(g.prefix), str(g.environment), str(g.launchOptions), g.gamemode, g.mangohud, g.gamescope,
                str(g.gamescopeArgs), g.terminal, str(g.cover), str(g.hero), str(g.icon), g.artEdited, g.favorite,
                g.hidden, str(g.notes), g.addedAt, g.lastPlayed, g.playSeconds, str(g.version), str(g.latest),
                text(g.store), str(g.gpu), g.fpsLimit, str(g.beforeRun), str(g.afterRun), int(g.status), g.statusAt, g.rating, text(g.info)});
}

bool Database::remove(const QString &id, bool remember) {
    if (const auto g = game(id); g && remember)
        ignore(g->source, g->sourceId);
    return run(QStringLiteral("DELETE FROM games WHERE id = ?"), {id});
}

void Database::ignore(Source source, const QString &sourceId) {
    run(QStringLiteral("INSERT OR IGNORE INTO ignored VALUES (?, ?)"), {int(source), sourceId});
}

void Database::clearIgnored() { run(QStringLiteral("DELETE FROM ignored")); }

MergeResult Database::mergeScan(Source source, const QList<Game> &found) {
    MergeResult result;
    QSet<QString> ignoredIds;
    {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT source_id FROM ignored WHERE source = ?"));
        q.addBindValue(int(source));
        if (q.exec())
            while (q.next())
                ignoredIds << q.value(0).toString();
    }
    QHash<QString, Game> known;
    for (const auto &g : games())
        if (g.source == source)
            known.insert(g.id, g);
    const auto inCollection = memberships();

    m_db.transaction();
    for (const auto &scan : found) {
        if (ignoredIds.contains(scan.sourceId))
            continue;
        auto it = known.find(scan.id);
        if (it == known.end()) {
            if (scan.title.isEmpty())
                continue;
            Game g = scan;
            if (!g.addedAt)
                g.addedAt = QDateTime::currentSecsSinceEpoch();
            save(g);
            ++result.added;
            continue;
        }
        Game g = *it;
        known.erase(it);
        if (!g.titleEdited && !scan.title.isEmpty())
            g.title = scan.title;
        if (!g.artEdited) {
            if (!scan.cover.isEmpty()) g.cover = scan.cover;
            if (!scan.hero.isEmpty()) g.hero = scan.hero;
            if (!scan.icon.isEmpty()) g.icon = scan.icon;
        }
        g.kind = scan.kind;
        g.program = scan.program;
        if (source == Source::Menu) {
            g.arguments = scan.arguments;
            g.workingDir = scan.workingDir;
            g.terminal = scan.terminal;
        }
        g.availability = scan.availability;
        if (!scan.installDir.isEmpty()) g.installDir = scan.installDir;
        if (scan.sizeBytes) g.sizeBytes = scan.sizeBytes;
        if (isStore(source)) { // un gioco disinstallato non deve conservare cartella e versione
            g.installDir = scan.installDir;
            g.sizeBytes = scan.sizeBytes;
            g.version = scan.version;
            if (!scan.latest.isEmpty() || scan.version.isEmpty()) // vuota = il negozio non ha risposto
                g.latest = scan.latest;
            for (auto k = scan.store.begin(); k != scan.store.end(); ++k)
                g.store[k.key()] = k.value();
        }
        g.playSeconds = qMax(g.playSeconds, scan.playSeconds);
        g.lastPlayed = qMax(g.lastPlayed, scan.lastPlayed);
        save(g);
        ++result.updated;
    }
    for (Game g : std::as_const(known)) {
        ++result.missing;
        if (source == Source::Menu && untouched(g, inCollection)) {
            run(QStringLiteral("DELETE FROM games WHERE id = ?"), {g.id});
        } else if (g.availability != Availability::NotInstalled) {
            g.availability = Availability::NotInstalled;
            save(g);
        }
    }
    m_db.commit();
    return result;
}

void Database::forgetStore(Source source) {
    const auto inCollection = memberships();
    m_db.transaction();
    for (const auto &g : games())
        if (g.source == source && g.availability == Availability::NotInstalled && untouched(g, inCollection))
            run(QStringLiteral("DELETE FROM games WHERE id = ?"), {g.id});
    m_db.commit();
}

QList<Collection> Database::collections() {
    QList<Collection> out;
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT c.id, c.name, COUNT(g.game_id), c.rules FROM collections c LEFT JOIN collection_games g "
                              "ON g.collection_id = c.id GROUP BY c.id ORDER BY c.name COLLATE NOCASE")))
        while (q.next())
            out << Collection{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toInt(), object(q.value(3))};
    return out;
}

std::optional<qint64> Database::createCollection(const QString &name) {
    if (name.trimmed().isEmpty())
        return std::nullopt;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO collections (name) VALUES (?)"));
    q.addBindValue(name.trimmed());
    if (!q.exec()) {
        m_error = q.lastError().text();
        return std::nullopt;
    }
    return q.lastInsertId().toLongLong();
}

bool Database::renameCollection(qint64 id, const QString &name) {
    return !name.trimmed().isEmpty() &&
           run(QStringLiteral("UPDATE collections SET name = ? WHERE id = ?"), {name.trimmed(), id});
}

bool Database::setRules(qint64 collection, const QJsonObject &rules) {
    return run(QStringLiteral("UPDATE collections SET rules = ? WHERE id = ?"), {text(rules), collection});
}

bool Database::deleteCollection(qint64 id) {
    return run(QStringLiteral("DELETE FROM collections WHERE id = ?"), {id});
}

bool Database::setInCollection(const QString &gameId, qint64 collectionId, bool member) {
    return run(member ? QStringLiteral("INSERT OR IGNORE INTO collection_games (collection_id, game_id) VALUES (?, ?)")
                      : QStringLiteral("DELETE FROM collection_games WHERE collection_id = ? AND game_id = ?"),
               {collectionId, gameId});
}

QList<qint64> Database::collectionsOf(const QString &gameId) { return memberships().value(gameId); }

QHash<QString, QList<qint64>> Database::memberships() {
    QHash<QString, QList<qint64>> out;
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT game_id, collection_id FROM collection_games")))
        while (q.next())
            out[q.value(0).toString()] << q.value(1).toLongLong();
    return out;
}

qint64 Database::startSession(const QString &gameId, const QString &marker, qint64 now) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO sessions (game_id, marker, started_at, last_seen, open) VALUES (?, ?, ?, ?, 1)"));
    q.addBindValue(gameId);
    q.addBindValue(marker);
    q.addBindValue(now);
    q.addBindValue(now);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return 0;
    }
    const qint64 id = q.lastInsertId().toLongLong();
    run(QStringLiteral("UPDATE games SET last_played = ? WHERE id = ?"), {now, gameId});
    return id;
}

void Database::touchSession(qint64 id, qint64 now) {
    run(QStringLiteral("UPDATE sessions SET last_seen = ? WHERE id = ? AND open = 1"), {now, id});
}

void Database::finishSession(qint64 id, qint64 now, bool countTime) {
    m_db.transaction();
    if (countTime)
        run(QStringLiteral("UPDATE games SET play_seconds = play_seconds + (SELECT MAX(0, ? - started_at) FROM sessions "
                           "WHERE id = ? AND open = 1) WHERE id = (SELECT game_id FROM sessions WHERE id = ? AND open = 1)"),
            {now, id, id});
    run(QStringLiteral("UPDATE sessions SET last_seen = ?, open = 0 WHERE id = ? AND open = 1"), {now, id});
    m_db.commit();
}

static QList<PlaySession> readSessions(QSqlQuery &q) {
    QList<PlaySession> out;
    while (q.next())
        out << PlaySession{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(),
                           q.value(3).toLongLong(), q.value(4).toLongLong(), q.value(5).toBool()};
    return out;
}

QList<PlaySession> Database::openSessions() {
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT id, game_id, marker, started_at, last_seen, open FROM sessions WHERE open = 1"));
    return readSessions(q);
}

QList<PlaySession> Database::sessionsOf(const QString &gameId, int limit) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id, game_id, marker, started_at, last_seen, open FROM sessions WHERE game_id = ? "
                             "ORDER BY started_at DESC LIMIT ?"));
    q.addBindValue(gameId);
    q.addBindValue(limit);
    q.exec();
    return readSessions(q);
}

QList<PlaySession> Database::closedSessions(qint64 since) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id, game_id, marker, started_at, last_seen, open FROM sessions WHERE open = 0 AND last_seen >= ? "
                             "ORDER BY started_at"));
    q.addBindValue(since);
    q.exec();
    return readSessions(q);
}

void Database::addSession(const PlaySession &s) {
    run(QStringLiteral("INSERT INTO sessions (game_id, marker, started_at, last_seen, open) VALUES (?, ?, ?, ?, 0)"),
        {s.gameId, str(s.marker), s.startedAt, s.lastSeen});
}

// ---------------------------------------------------------------- profili, diario, album

QList<Profile> Database::profiles(const QString &gameId) {
    QList<Profile> out;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id, game_id, name, data FROM profiles WHERE ? = '' OR game_id = ? ORDER BY name COLLATE NOCASE, id"));
    q.addBindValue(str(gameId));
    q.addBindValue(str(gameId));
    if (q.exec())
        while (q.next())
            out << Profile{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(), object(q.value(3))};
    return out;
}

std::optional<qint64> Database::addProfile(const Profile &p) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO profiles (game_id, name, data) VALUES (?, ?, ?)"));
    q.addBindValue(p.gameId);
    q.addBindValue(p.name.trimmed());
    q.addBindValue(text(p.data));
    if (p.name.trimmed().isEmpty() || !q.exec()) {
        m_error = q.lastError().text();
        return std::nullopt;
    }
    return q.lastInsertId().toLongLong();
}

bool Database::saveProfile(const Profile &p) {
    return !p.name.trimmed().isEmpty() && run(QStringLiteral("UPDATE profiles SET name = ?, data = ? WHERE id = ?"), {p.name.trimmed(), text(p.data), p.id});
}

void Database::removeProfile(qint64 id) { run(QStringLiteral("DELETE FROM profiles WHERE id = ?"), {id}); }

QList<DiaryEntry> Database::diary(const QString &gameId) {
    QList<DiaryEntry> out;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id, game_id, written_at, text FROM diary WHERE ? = '' OR game_id = ? ORDER BY written_at DESC, id DESC"));
    q.addBindValue(str(gameId));
    q.addBindValue(str(gameId));
    if (q.exec())
        while (q.next())
            out << DiaryEntry{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toLongLong(), q.value(3).toString()};
    return out;
}

qint64 Database::addEntry(const DiaryEntry &e) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO diary (game_id, written_at, text) VALUES (?, ?, ?)"));
    q.addBindValue(e.gameId);
    q.addBindValue(e.writtenAt);
    q.addBindValue(e.text.trimmed());
    return !e.text.trimmed().isEmpty() && q.exec() ? q.lastInsertId().toLongLong() : 0;
}

void Database::setEntry(qint64 id, const QString &text) {
    if (text.trimmed().isEmpty())
        run(QStringLiteral("DELETE FROM diary WHERE id = ?"), {id});
    else
        run(QStringLiteral("UPDATE diary SET text = ? WHERE id = ?"), {text.trimmed(), id});
}

QList<Shot> Database::shots(const QString &gameId) {
    QList<Shot> out;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT path, game_id, taken_at FROM shots WHERE ? = '' OR game_id = ? ORDER BY taken_at DESC, path DESC"));
    q.addBindValue(str(gameId));
    q.addBindValue(str(gameId));
    if (q.exec())
        while (q.next())
            out << Shot{q.value(0).toString(), q.value(1).toString(), q.value(2).toLongLong()};
    return out;
}

void Database::addShots(const QList<Shot> &shots) {
    atomically([&] {
        for (const auto &s : shots)
            run(QStringLiteral("INSERT OR IGNORE INTO shots VALUES (?, ?, ?)"), {s.path, s.gameId, s.takenAt});
    });
}

void Database::removeShots(const QStringList &paths) {
    atomically([&] {
        for (const auto &path : paths)
            run(QStringLiteral("DELETE FROM shots WHERE path = ?"), {path});
    });
}

void Database::atomically(const std::function<void()> &work) {
    m_db.transaction();
    work();
    m_db.commit();
}

QHash<QString, QString> Database::settings() {
    QHash<QString, QString> out;
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT key, value FROM settings")))
        while (q.next())
            out.insert(q.value(0).toString(), q.value(1).toString());
    return out;
}

QString Database::setting(const QString &key, const QString &fallback) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
    q.addBindValue(key);
    return q.exec() && q.next() ? q.value(0).toString() : fallback;
}

void Database::setSetting(const QString &key, const QString &value) {
    run(QStringLiteral("INSERT INTO settings VALUES (?, ?) ON CONFLICT (key) DO UPDATE SET value = excluded.value"),
        {key, str(value)});
}

} // namespace grafite
