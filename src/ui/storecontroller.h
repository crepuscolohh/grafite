#pragma once
#include "core/database.h"
#include "core/downloads.h"

#include <QVariantMap>

namespace grafite {

// I negozi visti dall'interfaccia: accesso, installazioni, aggiornamenti. In QML si chiama Stores.
class StoreController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    Q_PROPERTY(QVariantList downloads READ downloads NOTIFY downloadsChanged)
    // id del gioco → stato del suo download. Cambia ogni secondo, quindi sta per conto suo.
    Q_PROPERTY(QVariantMap tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(QVariantList updates READ updates NOTIFY updatesChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY downloadsChanged)

public:
    using Installed = QHash<int, QHash<QString, InstalledGame>>;

    StoreController(Database &db, const QString &dataDir, const QString &home, QObject *parent = nullptr);

    StoreClient &client() { return m_client; }
    Downloads &queue() { return m_queue; }
    void start(); // riprende i download; da chiamare a finestra aperta
    // Dice se un gioco è aperto: in quel caso non si aggiorna né si disinstalla.
    void setInUse(std::function<bool(const QString &)> check) { m_inUse = check; m_queue.setInUse(std::move(check)); }
    void gameClosed() { m_queue.poke(); }
    void setLanguage(const QString &code);

    QVariantList list() const;
    QVariantList downloads() const;
    QVariantMap tasks() const;
    QVariantList updates() const { return m_updates; }
    QString currentId() const;
    bool isBusy(const QString &id) const { return m_queue.find(id) || m_queue.uninstalling(id); }

    // Legge i registri dei negozi: lenta, da usare fuori dal thread dell'interfaccia.
    static Installed readAllInstalled(const QString &storesDir);
    QString storesDir() const { return m_client.dir(); }
    bool applyInstalledGames(const Installed &installed); // vero se è cambiato qualcosa
    void refreshUpdates();

    // Accesso
    Q_INVOKABLE void fetchTool(int source);
    Q_INVOKABLE void openSignIn(int source);
    Q_INVOKABLE void signIn(int source, const QString &text);
    // Il codice negli appunti, se c'è senza ombra di dubbio.
    Q_INVOKABLE QString codeInClipboard(int source) const;
    Q_INVOKABLE void signOut(int source);
    Q_INVOKABLE void sync(int source);
    Q_INVOKABLE void syncAll();
    void syncIfStale();

    // Installazione
    Q_INVOKABLE void plan(const QString &id, bool native, const QString &language);
    Q_INVOKABLE QString gamesDir() const;
    Q_INVOKABLE qint64 freeSpace(const QString &path) const;
    Q_INVOKABLE void install(const QString &id, const QVariantMap &options);
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void verify(const QString &id);
    void uninstall(const QString &id, bool withPrefix); // dal QML si passa da App.uninstall
    Q_INVOKABLE void pause(const QString &id) { m_queue.pause(id); }
    Q_INVOKABLE void resume(const QString &id) { m_queue.resume(id); }
    Q_INVOKABLE void cancel(const QString &id) { m_queue.cancel(id); }
    Q_INVOKABLE static QString logId(const QString &id) { return Downloads::logId(id); }

    // Prepara l'avvio e chiama `ready` con la copia da avviare. Falso se lo sta già facendo.
    bool prepare(const Game &game, std::function<void(const Game &)> ready);

signals:
    void changed();
    void downloadsChanged();
    void tasksChanged();
    void updatesChanged();
    void clipboardChanged();
    void toolReady(int source, const QString &error);
    void signInOpened(int source, const QString &error);
    void signedIn(int source, const QString &error);
    void planned(const QString &id, const QVariantMap &plan);
    void libraryChanged();                // molti giochi cambiati
    void gameChanged(const QString &id);
    void uninstalled(const QString &id, bool withPrefix);
    void message(const QString &text);
    void notice(const QString &title, const QString &text, const QString &logId);

private:
    std::optional<Game> game(const QString &id) const { return m_db.game(id); }
    void enqueue(const Game &game, Downloads::Action action);
    void onFinished(const Downloads::Job &job);
    void onUninstalled(const QString &id, const QString &error, const QString &leftover);
    void autoUpdate(Source source);
    QString taskText(const Downloads::Job &job) const;

    Database &m_db;
    QString m_home;
    QLocale m_locale;
    StoreClient m_client;
    Downloads m_queue;
    std::function<bool(const QString &)> m_inUse;
    QVariantList m_updates;
    QSet<QString> m_preparing, m_withPrefix;
    QSet<int> m_syncAgain;
    bool m_started = false;
};

} // namespace grafite
