#pragma once
#include "core/game.h"

#include <QSqlDatabase>
#include <functional>
#include <optional>

namespace grafite {

struct MergeResult {
    int added = 0;
    int updated = 0;
    int missing = 0;
};

class Database {
public:
    explicit Database(const QString &path); // va bene anche ":memory:"
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool isOpen() const { return m_open; }
    QString lastError() const { return m_error; }

    QList<Game> games();
    std::optional<Game> game(const QString &id);
    bool save(const Game &game);
    // remember = true impedisce alla prossima scansione di aggiungere di nuovo il gioco.
    bool remove(const QString &id, bool remember);
    void ignore(Source source, const QString &sourceId);
    void clearIgnored();

    // Allinea una sorgente a ciò che ha trovato la scansione. Quello che ha impostato l'utente
    // (titolo, immagini, preferiti, note, avvio) non viene mai toccato.
    MergeResult mergeScan(Source source, const QList<Game> &found);
    // Dopo l'uscita da un negozio: toglie i suoi giochi non installati, tranne quelli giocati o modificati.
    void forgetStore(Source source);

    QList<Collection> collections();
    std::optional<qint64> createCollection(const QString &name);
    bool renameCollection(qint64 id, const QString &name);
    bool setRules(qint64 collection, const QJsonObject &rules);
    bool deleteCollection(qint64 id);
    bool setInCollection(const QString &gameId, qint64 collectionId, bool member);
    QList<qint64> collectionsOf(const QString &gameId);
    QHash<QString, QList<qint64>> memberships();

    qint64 startSession(const QString &gameId, const QString &marker, qint64 now);
    void touchSession(qint64 id, qint64 now);
    // Chiude la partita; countTime ne aggiunge la durata alle ore di gioco.
    void finishSession(qint64 id, qint64 now, bool countTime);
    QList<PlaySession> openSessions();
    QList<PlaySession> sessionsOf(const QString &gameId, int limit);
    QList<PlaySession> closedSessions(qint64 since = 0); // dalla più vecchia
    void addSession(const PlaySession &session);         // già finita, da un altro computer

    QList<Profile> profiles(const QString &gameId = {}); // vuoto = di tutti i giochi
    std::optional<qint64> addProfile(const Profile &profile);
    bool saveProfile(const Profile &profile);
    void removeProfile(qint64 id);

    QList<DiaryEntry> diary(const QString &gameId = {}); // dalla più recente
    qint64 addEntry(const DiaryEntry &entry);
    void setEntry(qint64 id, const QString &text);       // un testo vuoto la elimina

    QList<Shot> shots(const QString &gameId = {});       // dalla più recente
    void addShots(const QList<Shot> &shots);
    void removeShots(const QStringList &paths);

    QString setting(const QString &key, const QString &fallback = {});
    void setSetting(const QString &key, const QString &value);
    QHash<QString, QString> settings();
    // Tutto dentro una sola transazione: o si salva ogni cosa, o niente.
    void atomically(const std::function<void()> &work);

private:
    bool migrate();
    bool run(const QString &sql, const QVariantList &values = {});

    QString m_connection;
    QSqlDatabase m_db;
    QString m_error;
    bool m_open = false;
};

} // namespace grafite
