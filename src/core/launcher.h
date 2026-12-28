#pragma once
#include "core/database.h"
#include "core/runners.h"
#include "core/steam.h"

#include <QObject>
#include <QProcessEnvironment>
#include <QTimer>

namespace grafite {

struct LaunchContext {
    QList<SteamInstall> steam;
    QList<Runner> runners;
    QList<Emulator> emulators;
    QList<Gpu> gpus;
    Tools tools;
    QString prefixRoot;      // dove ogni gioco Windows ha il suo prefix
    QString defaultRunnerId; // vuoto = defaultRunner()
};

struct LaunchSpec {
    QString program;
    QStringList arguments;
    QString workingDir;
    QList<std::pair<QString, QString>> environment; // in aggiunta a quello attuale
    QString prefix;                                 // il prefix Windows usato, se c'è
    QString error;                                  // presente quando il gioco non si può avviare
    bool ok() const { return error.isEmpty() && !program.isEmpty(); }
};

// Calcola la riga di comando completa. Non tocca né il disco né i processi.
LaunchSpec buildLaunch(const Game &game, const LaunchContext &context);
// Il prefix di un gioco, che esista già oppure no.
QString prefixFor(const Game &game, const LaunchContext &context);
// Il disco C: dentro un prefix creato da Wine o da Proton.
QString driveC(const QString &prefix);
const Runner *runnerFor(const Game &game, const LaunchContext &context);

// Avvia i giochi e li segue finché termina l'ultimo processo, anche se Grafite viene riavviato.
class Launcher : public QObject {
    Q_OBJECT
public:
    enum class State { Starting, Running, Stopping };
    Q_ENUM(State)

    struct Active {
        Game game;
        QString marker;
        State state = State::Starting;
        qint64 sessionId = 0;
        qint64 startedAt = 0;
        qint64 requestedAt = 0;
        qint64 stopRequestedAt = 0;
        int misses = 0;
        bool transient = false; // strumenti e installer: nessuna ora di gioco
    };

    Launcher(Database &db, QString logDir, QObject *parent = nullptr);

    LaunchContext &context() { return m_context; }
    const LaunchContext &context() const { return m_context; }

    // Restituisce una stringa vuota, o il motivo per cui il gioco non parte.
    QString launch(const Game &game);
    // Esegue qualcosa con le impostazioni del gioco senza contarlo come partita.
    QString launchTransient(Game game, const QString &id);
    void stop(const QString &gameId);
    void recover(); // riprende le partite lasciate aperte da un'esecuzione precedente

    bool isActive(const QString &gameId) const { return m_active.contains(gameId); }
    QList<Active> active() const { return m_active.values(); }
    QString logPath(const QString &gameId) const;
    void setPollInterval(int milliseconds) { m_timer.setInterval(milliseconds); }

    static constexpr int kSteamTimeoutSeconds = 300;

signals:
    void changed();
    void started(const QString &gameId);
    void finished(const QString &gameId, qint64 seconds, bool transient);
    void problem(const QString &gameId, const QString &message);

public slots:
    void poll();

private:
    QString start(const Game &game, bool transient);
    QList<qint64> pidsOf(const Active &a) const;
    void close(const QString &gameId, bool ran);

    Database &m_db;
    QString m_logDir;
    LaunchContext m_context;
    QHash<QString, Active> m_active;
    QTimer m_timer;
};

} // namespace grafite
