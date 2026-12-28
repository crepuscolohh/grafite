#pragma once
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <functional>

class QNetworkReply;

namespace grafite {

// Perché una richiesta non è riuscita, in parole semplici e nella lingua di Grafite: Qt userebbe quella del sistema.
QString networkReason(const QNetworkReply *reply);

// Richieste a servizi pubblici, senza biscotti né accessi.
class Fetcher : public QObject {
    Q_OBJECT
public:
    explicit Fetcher(QObject *parent = nullptr);
    // Per le prove: https://host/percorso diventa <server>/host/percorso.
    void setServer(const QString &server) { m_server = server; }

    using Done = std::function<void(const QByteArray &body, const QString &error)>;
    void get(const QUrl &url, Done done);
    // Scrive su disco man mano. `cancel` lo interrompe: `done` arriva lo stesso, con un errore.
    void download(const QUrl &url, const QString &path, std::function<void(qint64 done, qint64 total)> progress, std::function<void(const QString &error)> done);
    void cancel();

private:
    QUrl real(const QUrl &url) const;

    QNetworkAccessManager m_net;
    QNetworkReply *m_download = nullptr;
    QString m_server;
};

} // namespace grafite
