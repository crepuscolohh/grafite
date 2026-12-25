#include "ui/imageproviders.h"


#include <QFile>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QSvgRenderer>
#include <QTextLayout>
#include <QUrl>
#include <QUrlQuery>

namespace grafite {
namespace {

QImage loadCropped(const QString &path, const QSize &size) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (original.isValid()) {
        // Decodificare già alla misura finale mantiene fluido lo scorrimento.
        const QSize scaled = original.scaled(size, Qt::KeepAspectRatioByExpanding);
        if (scaled.width() < original.width())
            reader.setScaledSize(scaled);
    }
    QImage image = reader.read();
    if (image.isNull())
        return image;
    image = image.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    return image.copy(QRect(QPoint((image.width() - size.width()) / 2, (image.height() - size.height()) / 2), size));
}

void hatch(QPainter &p, const QSize &size, const QString &seed, const QColor &ink) {
    // Stesso titolo, stesso disegno. Due strati di tratti ad angoli diversi, come un'ombreggiatura a matita.
    QRandomGenerator random(quint32(qHash(seed, 7)));
    const double reach = std::hypot(size.width(), size.height());
    const double angle = 25 + random.bounded(40);
    for (int layer = 0; layer < 2; ++layer) {
        p.save();
        p.translate(size.width() / 2.0, size.height() / 2.0);
        p.rotate(layer ? -angle : angle);
        const double step = std::min(size.width(), size.height()) / (layer ? 34.0 : 52.0);
        const double focus = (random.generateDouble() - 0.5) * reach * 0.6;
        for (double y = -reach / 2; y < reach / 2; y += step) {
            const double near = std::exp(-std::pow((y - focus) / (reach * 0.22), 2));
            QColor c = ink;
            c.setAlphaF(float((0.015 + 0.13 * near) * (0.55 + 0.45 * random.generateDouble())));
            p.setPen(QPen(c, step * (0.35 + 0.5 * random.generateDouble()), Qt::SolidLine, Qt::RoundCap));
            const double bend = (random.generateDouble() - 0.5) * step;
            p.drawLine(QPointF(-reach / 2, y), QPointF(reach / 2, y + bend));
        }
        p.restore();
    }
}

QImage drawPlaceholder(const QSize &size, const QUrlQuery &q) {
    const QString title = q.queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded);
    const QColor paper(q.queryItemValue(QStringLiteral("paper"), QUrl::FullyDecoded));
    const QColor ink(q.queryItemValue(QStringLiteral("ink"), QUrl::FullyDecoded));
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(paper);
    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    hatch(p, size, title, ink);
    if (size.width() > size.height()) // nei banner il titolo sta altrove
        return image;

    const double w = size.width(), margin = w * 0.1;
    const QString iconFile = q.queryItemValue(QStringLiteral("icon"), QUrl::FullyDecoded);
    const QImage icon = iconFile.isEmpty() ? QImage() : QImage(iconFile);
    if (!icon.isNull()) {
        const int side = int(w * 0.44);
        const QImage scaled = icon.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        p.drawImage(QPointF((w - scaled.width()) / 2, size.height() * 0.40 - scaled.height() / 2.0), scaled);
        return image; // il titolo è scritto sotto la copertina
    }
    if (w < 80)
        return image;
    QFont font = p.font();
    font.setWeight(QFont::DemiBold);
    const QRectF area(margin, margin, w - 2 * margin, size.height() - 2 * margin);
    constexpr int flags = Qt::AlignLeft | Qt::AlignBottom | Qt::TextWordWrap;
    for (int px = int(w * 0.15); px >= 8; --px) {
        font.setPixelSize(px);
        p.setFont(font);
        const QRectF bounds = p.boundingRect(area, flags, title);
        if (bounds.width() <= area.width() + 1 && bounds.height() <= area.height() * 0.8)
            break;
    }
    p.setPen(ink);
    p.drawText(area, flags, title);
    return image;
}

// Il lavoro e la risposta sono oggetti separati: chiudendo la finestra Qt può eliminare la risposta
// mentre il disegno è ancora in corso.
class ArtJob : public QObject, public QRunnable {
    Q_OBJECT
public:
    ArtJob(QString id, QSize size) : m_id(std::move(id)), m_size(size) {}
    void run() override { emit done(renderArt(m_id, m_size)); }
signals:
    void done(const QImage &image);

private:
    QString m_id;
    QSize m_size;
};

class ArtResponse : public QQuickImageResponse {
public:
    ArtResponse(const QString &id, const QSize &size, QThreadPool &pool) {
        auto *job = new ArtJob(id, size);
        connect(job, &ArtJob::done, this, [this](const QImage &image) {
            m_image = image;
            emit finished();
        }, Qt::QueuedConnection);
        pool.start(job);
    }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }

private:
    QImage m_image;
};

} // namespace

QImage renderArt(const QString &id, const QSize &requested) {
    const QUrlQuery q(id.section(u'?', 1));
    const bool wide = id.startsWith(u"hero");
    const QSize size = requested.width() > 0 && requested.height() > 0
                           ? requested.boundedTo(QSize(4096, 4096))
                           : wide ? QSize(1280, 420) : QSize(300, 450);
    const QString file = q.queryItemValue(QStringLiteral("file"), QUrl::FullyDecoded);
    QImage image = file.isEmpty() ? QImage() : loadCropped(file, size);
    if (image.isNull())
        image = drawPlaceholder(size, q);

    if (q.queryItemValue(QStringLiteral("grey")) == u"1") {
        image = image.convertToFormat(QImage::Format_Grayscale8).convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter dim(&image);
        QColor paper(q.queryItemValue(QStringLiteral("paper"), QUrl::FullyDecoded));
        paper.setAlphaF(0.45f);
        dim.fillRect(image.rect(), paper);
    }
    const double radius = q.queryItemValue(QStringLiteral("radius")).toDouble();
    if (radius <= 0)
        return image;
    QImage rounded(size, QImage::Format_ARGB32_Premultiplied);
    rounded.fill(Qt::transparent);
    QPainter p(&rounded);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(image);
    p.drawRoundedRect(rounded.rect(), radius, radius);
    return rounded;
}

QQuickImageResponse *ArtProvider::requestImageResponse(const QString &id, const QSize &size) {
    return new ArtResponse(id, size, m_pool);
}

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requested) {
    QFile f(QStringLiteral(":/qml/icons/") + id.section(u'?', 0, 0) + QStringLiteral(".svg"));
    const QSize target = requested.width() > 0 ? requested : QSize(24, 24);
    QPixmap out(target);
    out.fill(Qt::transparent);
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray svg = f.readAll();
        svg.replace("currentColor", QUrl::fromPercentEncoding(id.section(u'?', 1).toUtf8()).toUtf8());
        QSvgRenderer renderer(svg);
        QPainter p(&out);
        renderer.render(&p);
    }
    if (size)
        *size = target;
    return out;
}

} // namespace grafite

#include "imageproviders.moc"
