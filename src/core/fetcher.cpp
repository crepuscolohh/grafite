#include "core/fetcher.h"

#include <QCoreApplication>
#include <QFile>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <memory>

namespace grafite {
using namespace Qt::StringLiterals;

Fetcher::Fetcher(QObject *parent) : QObject(parent) {}

QUrl Fetcher::real(const QUrl &url) const {
    if (m_server.isEmpty())
        return url;
    QUrl out(m_server + u'/' + url.host() + url.path());
    out.setQuery(url.query());
    return out;
}

QString networkReason(const QNetworkReply *reply) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 429)
        return QCoreApplication::translate("Fetcher", "too many requests. Try again in a few minutes.");
    if (status >= 400)
        return QCoreApplication::translate("Fetcher", "the site answered with error %1.").arg(status);
    if (reply->error() == QNetworkReply::OperationCanceledError || reply->error() == QNetworkReply::TimeoutError)
        return QCoreApplication::translate("Fetcher", "the site took too long to answer. Try again.");
    return QCoreApplication::translate("Fetcher", "the site cannot be reached. Check your connection.");
}

static QNetworkRequest request(const QUrl &url, int timeout) {
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, u"Grafite/" GRAFITE_VERSION ""_s);
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(timeout);
    return r;
}

void Fetcher::get(const QUrl &url, Done done) {
    auto *reply = m_net.get(request(real(url), 20000));
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        const bool ok = reply->error() == QNetworkReply::NoError;
        done(ok ? reply->readAll() : QByteArray(), ok ? QString() : networkReason(reply));
    });
}

void Fetcher::download(const QUrl &url, const QString &path, std::function<void(qint64, qint64)> progress, std::function<void(const QString &)> done) {
    auto file = std::make_shared<QFile>(path);
    if (m_download || !file->open(QIODevice::WriteOnly))
        return done(m_download ? u"busy"_s : file->errorString());
    m_download = m_net.get(request(real(url), 60000)); // il tempo senza ricevere niente, non quello totale
    auto *reply = m_download;
    auto save = [reply, file] {
        if (const QByteArray data = reply->readAll(); file->error() == QFile::NoError && file->write(data) != data.size())
            reply->abort(); // disco pieno
    };
    connect(reply, &QNetworkReply::readyRead, this, save);
    connect(reply, &QNetworkReply::downloadProgress, this, [progress = std::move(progress)](qint64 now, qint64 total) { progress(now, total); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, save, done = std::move(done)] {
        reply->deleteLater();
        m_download = nullptr;
        const bool ok = reply->error() == QNetworkReply::NoError;
        if (ok)
            save();
        const QString error = file->error() != QFile::NoError || !file->flush() ? file->errorString() : ok ? QString() : networkReason(reply);
        file->close();
        if (!error.isEmpty())
            file->remove();
        done(error);
    });
}

void Fetcher::cancel() {
    if (m_download)
        m_download->abort();
}

} // namespace grafite
