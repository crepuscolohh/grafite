#pragma once
#include "core/catalogue.h"
#include "core/fetcher.h"
#include "core/otherlaunchers.h"
#include "core/protons.h"
#include "core/storage.h"
#include "ui/controller.h"

namespace grafite {

// La cassetta degli attrezzi: versioni di Proton, componenti di Windows, giochi degli altri launcher, spazio su disco.
// In QML si chiama Toolbox.
class Toolbox : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList protons READ protons NOTIFY protonsChanged)       // quelle scaricate da Grafite
    Q_PROPERTY(QVariantList releases READ releases NOTIFY protonsChanged)     // quelle che si possono scaricare
    Q_PROPERTY(QVariantMap job READ job NOTIFY jobChanged)                    // {name, percent, text} del download in corso
    Q_PROPERTY(bool reading READ reading NOTIFY protonsChanged)
    Q_PROPERTY(QString releasesError READ releasesError NOTIFY protonsChanged)
    Q_PROPERTY(QVariantList foreign READ foreign NOTIFY foreignChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY foreignChanged)
    Q_PROPERTY(QVariantMap storage READ storage NOTIFY storageChanged)
    Q_PROPERTY(bool measuring READ measuring NOTIFY storageChanged)
public:
    explicit Toolbox(Controller &app, QObject *parent = nullptr);
    ~Toolbox() override;

    Fetcher &fetcher() { return m_fetcher; }

    QVariantList protons() const;
    QVariantList releases() const;
    QVariantMap job() const { return m_job; }
    bool reading() const { return m_reading; }
    QString releasesError() const { return m_releasesError; }
    Q_INVOKABLE void refreshProtons();  // solo ciò che è su disco
    Q_INVOKABLE void loadReleases();    // chiede l'elenco in rete
    Q_INVOKABLE void download(const QString &name);
    Q_INVOKABLE void cancelDownload();
    Q_INVOKABLE void removeProton(const QString &name);

    // Componenti di Windows, con winetricks. `installed` viene dal suo registro dentro il prefix.
    Q_INVOKABLE QVariantList components(const QString &gameId) const;

    // Giochi già presenti in altri launcher
    QVariantList foreign() const { return m_foreign; }
    bool searching() const { return m_searching; }
    Q_INVOKABLE void lookElsewhere();
    Q_INVOKABLE void bringIn(const QStringList &ids);

    // Spazio
    QVariantMap storage() const { return m_storage; }
    bool measuring() const { return m_measuring; }
    Q_INVOKABLE void measure();
    Q_INVOKABLE void trashLeftover(const QString &path);

signals:
    void protonsChanged();
    void jobChanged();
    void foreignChanged();
    void storageChanged();

private:
    void setJob(const QString &name, double percent, const QString &text);
    void adopt(const RunnerRelease &release, const QString &archive, const QByteArray &hash);
    QSet<QString> prefixesInUse() const;
    void describeStorage(); // i testi di `storage`, nella lingua di adesso

    Controller &m_app;
    Database &m_db;
    Fetcher m_fetcher;
    QList<OwnRunner> m_own;
    QList<RunnerRelease> m_releases;
    QString m_releasesError;
    QVariantMap m_job, m_storage;
    QList<Disk> m_disks; // vuota finché non si è misurato
    QList<Leftover> m_leftovers;
    QHash<QString, Game> m_found; // dagli altri launcher
    QVariantList m_foreign;
    bool m_reading = false, m_searching = false, m_measuring = false;
};

} // namespace grafite
