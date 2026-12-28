#pragma once
#include <QImage>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQueue>
#include <QUrl>
#include <functional>

namespace grafite {

struct ArtMatch {
    QString appId;
    QString name;
    QString coverUrl;
    QString heroUrl;
};

// Trova le copertine nel catalogo pubblico di Steam. Viene inviato solo il titolo cercato.
class Artwork : public QObject {
    Q_OBJECT
public:
    explicit Artwork(QString artDir, QObject *parent = nullptr);

    // Per le prove: https://host/percorso diventa <server>/host/percorso.
    void setServer(const QString &server) { m_server = server; }

    using Matches = std::function<void(const QList<ArtMatch> &, const QString &error)>;
    void search(const QString &title, Matches done);
    void forApps(const QStringList &appIds, Matches done);
    // Salva l'immagine come <artDir>/<name>.<ext>; la callback riceve il percorso, o una stringa vuota.
    void download(const QString &url, const QString &name, std::function<void(const QString &)> done);

    QString store(const QImage &image, const QString &name) const;
    // Copia un'immagine scelta dall'utente, così resta anche se l'originale viene cancellato.
    QString adopt(const QString &path, const QString &name) const;

    static QList<ArtMatch> parseItems(const QByteArray &json);
    static QStringList parseSearch(const QByteArray &json);

private:
    void get(const QUrl &url, std::function<void(const QByteArray &, const QString &error)> done);
    QString freshPath(const QString &name, const QString &suffix) const;

    void next();

    QNetworkAccessManager m_net;
    QString m_artDir, m_server;
    // Poche richieste insieme: con centinaia di copertine le ultime scadrebbero in attesa.
    QQueue<std::pair<QUrl, std::function<void(const QByteArray &, const QString &)>>> m_waiting;
    int m_running = 0;
};

} // namespace grafite
