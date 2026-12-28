#include "core/artwork.h"
#include "core/fetcher.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>

namespace grafite {

static const char kImages[] = "https://shared.steamstatic.com/store_item_assets/";

Artwork::Artwork(QString artDir, QObject *parent) : QObject(parent), m_artDir(std::move(artDir)) {
    m_net.setTransferTimeout(15000);
}

void Artwork::get(const QUrl &url, std::function<void(const QByteArray &, const QString &)> done) {
    m_waiting.enqueue({url, std::move(done)});
    next();
}

void Artwork::next() {
    if (m_running >= 6 || m_waiting.isEmpty())
        return;
    ++m_running;
    auto [url, done] = m_waiting.dequeue();
    QUrl real = url;
    if (!m_server.isEmpty()) {
        real = QUrl(m_server + u'/' + url.host() + url.path());
        real.setQuery(url.query());
    }
    QNetworkRequest request(real);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Grafite/" GRAFITE_VERSION));
    auto *reply = m_net.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        reply->deleteLater();
        const bool ok = reply->error() == QNetworkReply::NoError;
        --m_running;
        next();
        done(ok ? reply->readAll() : QByteArray(), ok ? QString() : networkReason(reply));
    });
}

QStringList Artwork::parseSearch(const QByteArray &json) {
    QStringList out;
    for (const auto &item : QJsonDocument::fromJson(json).object().value(QLatin1String("items")).toArray())
        if (const auto id = item.toObject().value(QLatin1String("id")).toInteger(); id > 0)
            out << QString::number(id);
    return out;
}

QList<ArtMatch> Artwork::parseItems(const QByteArray &json) {
    QList<ArtMatch> out;
    const auto items = QJsonDocument::fromJson(json).object().value(QLatin1String("response")).toObject()
                           .value(QLatin1String("store_items")).toArray();
    for (const auto &value : items) {
        const auto item = value.toObject();
        const auto assets = item.value(QLatin1String("assets")).toObject();
        const QString format = assets.value(QLatin1String("asset_url_format")).toString();
        auto url = [&](std::initializer_list<const char *> names) {
            for (const char *name : names)
                if (const QString file = assets.value(QLatin1String(name)).toString(); !file.isEmpty() && !format.isEmpty())
                    return QLatin1String(kImages) + QString(format).replace(QStringLiteral("${FILENAME}"), file);
            return QString();
        };
        const ArtMatch m{QString::number(item.value(QLatin1String("appid")).toInteger()),
                         item.value(QLatin1String("name")).toString(),
                         url({"library_capsule_2x", "library_capsule", "hero_capsule"}),
                         url({"library_hero", "main_capsule", "header"})};
        if (!m.coverUrl.isEmpty())
            out << m;
    }
    return out;
}

void Artwork::search(const QString &title, Matches done) {
    QUrl url(QStringLiteral("https://store.steampowered.com/api/storesearch/"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("term"), QString::fromLatin1(QUrl::toPercentEncoding(title)));
    q.addQueryItem(QStringLiteral("l"), QStringLiteral("english"));
    q.addQueryItem(QStringLiteral("cc"), QStringLiteral("US"));
    url.setQuery(q);
    get(url, [this, done = std::move(done)](const QByteArray &body, const QString &error) {
        const auto ids = parseSearch(body);
        if (ids.isEmpty())
            return done({}, error);
        forApps(ids, done);
    });
}

void Artwork::forApps(const QStringList &appIds, Matches done) {
    QJsonArray ids;
    for (const auto &id : appIds)
        ids << QJsonObject{{QStringLiteral("appid"), id.toLongLong()}};
    const QJsonObject input{
        {QStringLiteral("ids"), ids},
        {QStringLiteral("context"), QJsonObject{{QStringLiteral("language"), QStringLiteral("english")},
                                                {QStringLiteral("country_code"), QStringLiteral("US")}}},
        {QStringLiteral("data_request"), QJsonObject{{QStringLiteral("include_assets"), true}}}};
    QUrl url(QStringLiteral("https://api.steampowered.com/IStoreBrowseService/GetItems/v1/"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("input_json"),
                   QString::fromLatin1(QUrl::toPercentEncoding(QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact)))));
    url.setQuery(q);
    get(url, [done = std::move(done)](const QByteArray &body, const QString &error) { done(parseItems(body), error); });
}

QString Artwork::freshPath(const QString &name, const QString &suffix) const {
    static const QRegularExpression unsafe(QStringLiteral("[^A-Za-z0-9._-]"));
    const QString base = QString(name).replace(unsafe, QStringLiteral("_"));
    QDir dir(m_artDir);
    dir.mkpath(QStringLiteral("."));
    for (const auto &old : dir.entryList({base + QStringLiteral("@*")}, QDir::Files))
        dir.remove(old);
    // Un nome nuovo ogni volta: le cache delle immagini usano il percorso come chiave.
    return dir.filePath(base + u'@' + QString::number(QDateTime::currentMSecsSinceEpoch()) + u'.' + suffix);
}

void Artwork::download(const QString &url, const QString &name, std::function<void(const QString &)> done) {
    get(QUrl(url), [this, name, done = std::move(done)](const QByteArray &body, const QString &) {
        if (QImage::fromData(body).isNull())
            return done({});
        const QString path = freshPath(name, body.startsWith("\x89PNG") ? QStringLiteral("png") : QStringLiteral("jpg"));
        QFile f(path);
        done(f.open(QIODevice::WriteOnly) && f.write(body) == body.size() ? path : QString());
    });
}

QString Artwork::store(const QImage &image, const QString &name) const {
    if (image.isNull())
        return {};
    const QString path = freshPath(name, QStringLiteral("png"));
    return image.save(path, "PNG") ? path : QString();
}

QString Artwork::adopt(const QString &path, const QString &name) const {
    QImage image(path);
    if (image.isNull())
        return {};
    if (image.width() > 2560)
        image = image.scaledToWidth(2560, Qt::SmoothTransformation);
    return store(image, name);
}

} // namespace grafite
