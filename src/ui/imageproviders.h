#pragma once
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>
#include <QThreadPool>

namespace grafite {

// image://art/cover?file=...&icon=...&title=...&radius=6&grey=1&paper=%23303030&ink=%23e8e8e8
// Ritaglia, arrotonda e, se serve, ingrigisce un'immagine. Se manca, disegna una copertina a tratti di matita.
class ArtProvider : public QQuickAsyncImageProvider {
public:
    explicit ArtProvider(QThreadPool &pool) : m_pool(pool) {}
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &size) override;

private:
    QThreadPool &m_pool; // di chi crea il provider, che deve aspettarlo prima di uscire
};

QImage renderArt(const QString &id, const QSize &size);

// image://icon/<name>?<color>: le icone SVG di qml/icons, in qualsiasi colore.
class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override;
};

} // namespace grafite
