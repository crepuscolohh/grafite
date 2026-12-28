#pragma once
#include "core/catalogue.h"
#include "core/fetcher.h"
#include "ui/controller.h"

namespace grafite {

// Ciò che si può sapere da fuori: informazioni e notizie dei giochi, obiettivi, giochi gratis, nuove versioni.
// In QML si chiama Discover. In rete si va solo su richiesta, o con l'opzione apposta attivata.
class Discover : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY factsChanged)               // del gioco aperto
    Q_PROPERTY(bool looking READ looking NOTIFY factsChanged)
    Q_PROPERTY(int lookingLeft READ lookingLeft NOTIFY factsChanged)           // quanti giochi restano, cercandoli tutti
    Q_PROPERTY(int unknown READ unknown NOTIFY genresChanged)                  // giochi di cui non si sa niente
    Q_PROPERTY(QVariantMap achievements READ achievements NOTIFY achievementsChanged)
    Q_PROPERTY(QVariantList genres READ genres NOTIFY genresChanged)           // quelli presenti nella libreria
    Q_PROPERTY(QVariantList freeGames READ freeGames NOTIFY freeChanged)
    Q_PROPERTY(bool freeBusy READ freeBusy NOTIFY freeChanged)
    Q_PROPERTY(QString freeError READ freeError NOTIFY freeChanged)
    Q_PROPERTY(QVariantMap release READ release NOTIFY releaseChanged)         // una versione di Grafite più nuova
    Q_PROPERTY(bool checking READ checking NOTIFY releaseChanged)
public:
    explicit Discover(Controller &app, QObject *parent = nullptr);

    Fetcher &fetcher() { return m_fetcher; }
    void start();
    void setOpener(std::function<void(const QUrl &)> opener) { m_opener = std::move(opener); } // per le prove
    void setPace(int milliseconds) { m_pace.setInterval(milliseconds); }

    QVariantMap facts() const;
    bool looking() const { return m_looking.contains(m_shown); }
    int lookingLeft() const { return int(m_waiting.size()); }
    int unknown() const;
    QVariantMap achievements() const { return m_achievements; }
    QVariantList genres() const;
    QVariantList freeGames() const;
    bool freeBusy() const { return m_freeBusy; }
    QString freeError() const { return m_freeError; }
    QVariantMap release() const;
    bool checking() const { return m_checking; }

    Q_INVOKABLE void look(const QString &gameId);
    Q_INVOKABLE void lookForAll();
    Q_INVOKABLE void stopLooking();
    Q_INVOKABLE void loadFreeGames() { loadFree(false); }
    Q_INVOKABLE void checkVersion() { checkRelease(false); }
    Q_INVOKABLE void openPage(const QUrl &url);
    static QString country(); // "IT", dalle impostazioni del sistema

signals:
    void factsChanged();
    void achievementsChanged();
    void genresChanged();
    void freeChanged();
    void releaseChanged();
    void announce(const QString &title, const QString &text); // una novità, anche a finestra chiusa

private:
    void onCurrent();
    void onHour();
    void readAchievements();
    void search(const QString &gameId, std::function<void(const QString &appId, const QString &error)> done);
    void fetch(const QString &gameId, const QString &appId, bool withNews);
    void finish(const QString &gameId, QJsonObject info, const QString &error);
    void loadNews(const QString &appId);
    void loadFree(bool quietly);
    void checkRelease(bool quietly);
    static bool canRunElsewhere(const Game &game);

    Controller &m_app;
    Database &m_db;
    Fetcher m_fetcher;
    std::function<void(const QUrl &)> m_opener;
    QTimer m_hourly, m_pace;
    QString m_shown;              // il gioco aperto
    QSet<QString> m_looking;
    QStringList m_waiting;        // quando si cercano tutti
    QHash<QString, QList<NewsItem>> m_news; // appId → notizie; restano finché Grafite è aperto
    QVariantMap m_achievements;
    QList<FreeGame> m_free;
    QString m_freeError;
    Release m_release;
    bool m_freeBusy = false, m_checking = false;
};

} // namespace grafite
