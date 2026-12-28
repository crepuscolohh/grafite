#pragma once
#include "core/artwork.h"
#include "core/importer.h"
#include "core/launcher.h"
#include "core/pro.h"
#include "ui/gamemodel.h"
#include "ui/storecontroller.h"

#include <QFileSystemWatcher>
#include <QUrl>
#include <QVariantMap>
#include <functional>
#include <memory>

namespace grafite {

// Tutto ciò che l'interfaccia può leggere e fare. In QML si chiama App.
class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(grafite::GameFilter *games READ filter CONSTANT)
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList collections READ collections NOTIFY libraryChanged)
    Q_PROPERTY(QVariantMap highlight READ highlight NOTIFY libraryChanged)
    Q_PROPERTY(QString currentId READ currentId WRITE setCurrentId NOTIFY currentChanged)
    Q_PROPERTY(QVariantMap current READ current NOTIFY currentChanged)
    Q_PROPERTY(QVariantList active READ active NOTIFY activeChanged)
    Q_PROPERTY(QVariantList runners READ runners NOTIFY systemChanged)
    Q_PROPERTY(QVariantList emulators READ emulators NOTIFY systemChanged)
    Q_PROPERTY(QVariantList gpus READ gpus NOTIFY systemChanged)
    Q_PROPERTY(QVariantMap tools READ tools NOTIFY systemChanged)
    Q_PROPERTY(QStringList steamLabels READ steamLabels NOTIFY systemChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool firstRun READ firstRun NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    Q_PROPERTY(QVariantList art READ art NOTIFY artChanged)
    Q_PROPERTY(bool artBusy READ artBusy NOTIFY artChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)

public:
    Controller(const QString &dataDir, const QString &home, QObject *parent = nullptr);
    ~Controller() override;

    Database &database() { return m_db; }
    // Per le prove: cerca i giochi del menu solo qui.
    void setMenuDirs(const QStringList &dirs) { m_menuDirs = dirs; }
    void setPollInterval(int milliseconds) { m_launcher.setPollInterval(milliseconds); }
    GameFilter *filter() { return &m_filter; }
    StoreController &stores() { return m_stores; }
    void setPro(ProModule &pro);
    ProModule &pro() { return *m_pro; }
    GameModel &library() { return m_model; }
    Artwork &artwork() { return m_artwork; }
    QString home() const { return m_home; }
    QString setLanguageFromSettings() { return m_language = languageCode(); }
    void refresh() { reload(); } // dopo aver cambiato il database da fuori
    void showGame(const QString &id) { changedGame(id); }
    Launcher &launcher() { return m_launcher; }
    QVariantMap counts() const;
    QVariantList collections();
    QVariantMap highlight() const;
    QString currentId() const { return m_currentId; }
    void setCurrentId(const QString &id);
    QVariantMap current();
    QVariantList active() const;
    QVariantList runners() const;
    QVariantList emulators() const;
    QVariantList gpus() const;
    QVariantMap tools() const;
    QStringList steamLabels() const;
    bool scanning() const { return m_scanning; }
    bool firstRun();
    QVariantMap settings();
    QVariantList languages() const;
    QVariantList art() const { return m_art; }
    bool artBusy() const { return m_artBusy; }
    QString version() const { return QStringLiteral(GRAFITE_VERSION); }
    QString dataDir() const { return m_dataDir; }
    QString runnersDir() const { return m_dataDir + QStringLiteral("/runners"); } // le versioni di Proton scaricate da Grafite

    // Scansioni
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void rescanIfStale();
    Q_INVOKABLE void restoreRemoved();
    // Configurazione guidata: cosa è stato trovato, poi cosa tenere.
    Q_INVOKABLE void detect();
    Q_INVOKABLE void finishWelcome(bool steam, const QStringList &menuIds, bool onlineArt);

    // Partite
    Q_INVOKABLE void play(const QString &id);
    void playAs(const Game &game); // con impostazioni diverse da quelle conservate
    Q_INVOKABLE void stop(const QString &id);
    Q_INVOKABLE void uninstall(const QString &id, bool withPrefix = false);
    Q_INVOKABLE void openInSteam(const QString &id);
    bool trashPrefix(const Game &game);

    // Modifiche
    Q_INVOKABLE void update(const QString &id, const QString &field, const QVariant &value);
    Q_INVOKABLE void remove(const QString &id, bool withPrefix);
    // Su tanti giochi insieme
    Q_INVOKABLE void updateMany(const QStringList &ids, const QString &field, const QVariant &value);
    Q_INVOKABLE void removeMany(const QStringList &ids);
    Q_INVOKABLE void collectMany(const QStringList &ids, qint64 collection, bool member);
    Q_INVOKABLE bool createCollection(const QString &name, const QString &withGame = {});
    Q_INVOKABLE bool renameCollection(qint64 id, const QString &name);
    Q_INVOKABLE void deleteCollection(qint64 id);
    Q_INVOKABLE void setInCollection(const QString &id, qint64 collection, bool member);
    Q_INVOKABLE void createShortcut(const QString &id);

    // Aggiunta di giochi: ogni funzione restituisce i candidati da far confermare.
    QVariantMap candidate(const QString &path, const QString &title, FileType type) const;
    Q_INVOKABLE QVariantList inspect(const QList<QUrl> &urls);
    Q_INVOKABLE QVariantList chooseFiles();
    Q_INVOKABLE QVariantList chooseFolder();
    Q_INVOKABLE void add(const QVariantList &candidates);
    Q_INVOKABLE bool runInstaller(const QString &path);
    Q_INVOKABLE void chooseInstaller();

    // Prefix Windows
    Q_INVOKABLE void prefixTool(const QString &id, const QString &tool);
    Q_INVOKABLE void openPath(const QString &path);
    Q_INVOKABLE QString chooseFile(const QString &title, const QString &current);
    Q_INVOKABLE QString chooseDir(const QString &title, const QString &current);
    Q_INVOKABLE QString log(const QString &id) const;
    Q_INVOKABLE QVariantList sessions(const QString &id);

    // Copertine
    Q_INVOKABLE void searchArt(const QString &title);
    Q_INVOKABLE void applyArt(const QString &id, const QString &coverUrl, const QString &heroUrl);
    Q_INVOKABLE void chooseArt(const QString &id, const QString &field);
    Q_INVOKABLE void resetArt(const QString &id);
    Q_INVOKABLE void fetchMissingArt();

    QString language() const { return m_language; }
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);

    // Testi pronti da mostrare
    Q_INVOKABLE QString duration(qint64 seconds) const;
    Q_INVOKABLE QString when(qint64 unixSeconds) const;
    Q_INVOKABLE QString size(qint64 bytes) const;
    Q_INVOKABLE QString sourceName(int source) const;
    Q_INVOKABLE QString imageSource(const QString &kind, const QString &file, const QString &icon, const QString &title,
                                    int radius, bool grey, const QColor &paper, const QColor &ink) const;

signals:
    void libraryChanged();
    void currentChanged();
    void activeChanged();
    void systemChanged();
    void scanningChanged();
    void settingsChanged();
    void artChanged();
    void languageChanged(const QString &code);
    void message(const QString &text);
    void failed(const QString &title, const QString &text, const QString &gameId);
    void detected(const QVariantMap &found);
    void installerDone(const QVariantList &candidates);
    void minimizeRequested();
    void installRequested(const QString &gameId);
    void gameStarted(const QString &gameId);                // partite vere, non strumenti e installer
    void gameClosed(const QString &gameId, qint64 seconds);

private:
    struct Scan {
        QList<SteamInstall> steam;
        QStringList libraryPaths;
        QList<Runner> runners;
        QList<Emulator> emulators;
        QList<Gpu> gpus;
        Tools tools;
        QList<Game> steamGames, menuGames;
        QHash<QString, bool> manualPresent;
        StoreController::Installed installed;
    };
    struct Install {
        QString title, prefix, runner;
        QStringList before;
    };

    static Scan scan(const QString &home, const QStringList &menuDirs, const QString &language, const QHash<QString, QString> &manual, const QString &storesDir, const QString &runnersDir);
    void startScan(std::function<void(const Scan &)> done);
    void applySystem(const Scan &scan);
    void merge(const Scan &scan, bool steam, bool menu);
    void storeIcons(QList<Game> &games);
    void reload();
    static bool change(Game &game, const QString &field, const QVariant &value); // falso = niente da salvare
    void forget(const Game &game);
    void changedGame(const QString &id);
    void watch(const Scan &scan);
    void onFinished(const QString &id, qint64 seconds, bool transient);
    void fetchArt(const QString &id, const QString &coverUrl, const QString &heroUrl, bool edited);
    void saveArt(const QString &id, const QString &cover, const QString &hero, bool edited);
    QString languageCode();
    bool openSteamUrl(const Game &game, const QString &url);
    void start(const Game &game);
    void searchMissingArt(const Game &game);

    QString m_dataDir, m_home, m_language;
    Database m_db;
    GameModel m_model;
    GameFilter m_filter;
    Launcher m_launcher;
    Artwork m_artwork;
    StoreController m_stores;
    ProModule m_noPro;
    ProModule *m_pro = &m_noPro;
    QSet<QString> m_artAsked; // una volta sola finché Grafite resta aperto
    QFileSystemWatcher m_watcher;
    QTimer m_rescanSoon;
    QString m_currentId;
    QStringList m_menuDirs;
    QVariantList m_art;
    QHash<QString, Install> m_installs;
    Scan m_detected;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    qint64 m_lastScan = 0;
    int m_artRequest = 0;
    bool m_scanning = false, m_scanAgain = false, m_artBusy = false;
};

} // namespace grafite
