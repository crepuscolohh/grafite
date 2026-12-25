#pragma once
#include "core/storeclient.h"

#include <QFile>
#include <QSet>
#include <QTimer>

namespace grafite {

// La coda di installazioni e aggiornamenti: uno alla volta, si può mettere in pausa e riprende
// da dove era rimasta anche dopo aver chiuso Grafite.
class Downloads : public QObject {
    Q_OBJECT
public:
    enum class Action { Install = 0, Update = 1, Repair = 2 };
    enum class State { Queued = 0, Running = 1, Stopping = 2, Paused = 3, Failed = 4 };

    struct Job {
        QString gameId, sourceId, title;
        Source source = Source::Epic;
        Action action = Action::Install;
        State state = State::Queued;
        QString path;     // la cartella esatta del gioco
        bool native = false;
        QString language; // solo GOG
        bool dlcs = true;
        QString version;  // quella che si sta scaricando, quando si conosce
        qint64 bytes = 0; // spazio occupato
        bool started = false; // qualcosa potrebbe già essere sul disco
        bool rechecking = false;
        Progress progress;
        QString error;
        QString marker;   // nell'ambiente dei processi, per ritrovarli
    };

    Downloads(StoreClient &client, QString logDir, QString home, QObject *parent = nullptr);
    ~Downloads() override;

    const QList<Job> &jobs() const { return m_jobs; }
    const Job *find(const QString &gameId) const;
    bool running() const { return m_process; }
    // Falso se il gioco è già in coda o si sta disinstallando.
    bool add(Job job);
    void pause(const QString &gameId);
    void resume(const QString &gameId); // anche per riprovare
    // Toglie dalla coda; se era un'installazione, cancella ciò che ha scaricato.
    void cancel(const QString &gameId);
    void pauseStore(Source source);
    void uninstall(const Game &game);
    bool uninstalling(const QString &gameId) const { return m_uninstalls.contains(gameId); }
    QStringList uninstalls() const { return m_uninstalls.keys(); }
    // Un gioco aperto non si tocca: il suo aggiornamento aspetta. Dopo che si è chiuso va chiamato poke().
    void setInUse(std::function<bool(const QString &gameId)> check) { m_inUse = std::move(check); }
    void poke() { pump(); }
    // Fuori dall'orario scelto la coda aspetta; ciò che era in corso riprenderà da dove è arrivato.
    void setHeld(bool held);
    bool held() const { return m_held; }
    void restore();  // riprende la coda lasciata dall'ultima volta
    void shutdown(); // ferma tutto e aspetta: i file già scaricati restano validi

    static QString logId(const QString &gameId) { return QStringLiteral("download:") + gameId; }
    static void command(const Job &job, QStringList &arguments);

signals:
    void changed();                          // coda o stati
    void progressed(const QString &gameId);  // solo i numeri
    void finished(const grafite::Downloads::Job &job);
    void failed(const grafite::Downloads::Job &job);
    void cancelled(const grafite::Downloads::Job &job);
    void uninstalled(const QString &gameId, const QString &error, const QString &leftover);

private:
    enum class Wish { None, Pause, Cancel, Yield };

    Job *job(const QString &gameId);
    void pump();
    void start(Job &job);
    void read(const QString &line);
    void interrupt(Wish wish);
    void kill();
    void ended(int code, bool started);
    void verify(const Job &job, int code);
    void conclude(const QString &gameId, const QString &error);
    void discard(const Job &job);
    void removeGame(const Game &game);
    void removed(const Game &game, const QString &error, const QString &leftover);
    void save() const;

    StoreClient &m_client;
    QString m_logDir, m_home;
    std::function<bool(const QString &)> m_inUse;
    QList<Job> m_jobs;
    QHash<QString, Game> m_uninstalls;     // richieste
    QSet<QString> m_removing;              // in corso adesso
    QProcess *m_process = nullptr;
    QString m_current;                     // il gioco di m_process
    Wish m_wish = Wish::None;
    QTimer m_patience;                     // poi si passa alle maniere forti
    QByteArray m_partial;
    QFile m_log;
    QString m_lastError;
    qint64 m_startedAt = 0;
    bool m_allDone = false, m_damaged = false, m_verifying = false, m_quitting = false, m_held = false;
};

} // namespace grafite
