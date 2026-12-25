#pragma once
// Attrezzi comuni alle prove che aprono l'interfaccia vera.
#include "ui/application.h"

#include <QApplication>
#include <QDir>
#include <QNetworkProxy>
#include <QNetworkProxyFactory>
#include <QElapsedTimer>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <functional>
#include <iostream>

using namespace grafite;

inline QStringList warnings;
inline int failures = 0;

inline void onMessage(QtMsgType type, const QMessageLogContext &, const QString &text) {
    if (type != QtDebugMsg && type != QtInfoMsg)
        warnings << text;
}
inline void check(bool ok, const char *what) {
    if (!ok) ++failures;
    std::cout << (ok ? "ok    " : "FALLITO ") << what << std::endl;
}
inline void wait(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}
template <typename F> inline bool until(F condition, int ms = 8000) {
    QElapsedTimer t;
    t.start();
    while (!condition() && t.elapsed() < ms) wait(20);
    return condition();
}
inline QQuickItem *findItem(QQuickItem *from, const std::function<bool(QQuickItem *)> &wanted) {
    if (wanted(from)) return from;
    for (auto *child : from->childItems())
        if (auto *found = findItem(child, wanted)) return found;
    return nullptr;
}
inline void write(const QString &path, const QByteArray &data, bool exec = false) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(data);
    f.close();
    if (exec) f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}
inline void picture(const QString &path, QSize size, QColor a, QColor b) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QImage image(size, QImage::Format_RGB32);
    QPainter p(&image);
    QLinearGradient g(0, 0, size.width(), size.height());
    g.setColorAt(0, a);
    g.setColorAt(1, b);
    p.fillRect(image.rect(), g);
    p.setPen(Qt::NoPen);
    p.setBrush(b.lighter(160));
    p.drawEllipse(QPointF(size.width() * 0.68, size.height() * 0.34), size.height() * 0.17, size.height() * 0.17);
    p.end();
    image.save(path, "JPG", 90);
}

// Le prove non escono mai sulla rete: tutto ciò che non è su questo computer trova una porta chiusa.
class NoNetwork : public QNetworkProxyFactory {
    QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery &query) override {
        const QString host = query.peerHostName();
        return {host == u"127.0.0.1" ? QNetworkProxy(QNetworkProxy::NoProxy) : QNetworkProxy(QNetworkProxy::HttpProxy, "127.0.0.1", 9)};
    }
};
// Niente della casa vera, né lo schermo né gli appunti, di chi esegue la prova.
inline void isolate(const QTemporaryDir &tmp) {
    qputenv("HOME", tmp.path().toUtf8());
    qputenv("XDG_DATA_HOME", (tmp.path() + "/.local/share").toUtf8());
    qputenv("XDG_DATA_DIRS", (tmp.path() + "/system").toUtf8());
    qputenv("LANG", "it_IT.UTF-8");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qInstallMessageHandler(onMessage);
    QNetworkProxyFactory::setApplicationProxyFactory(new NoNetwork);
}
inline int conclude() {
    warnings.removeDuplicates();
    for (const auto &text : warnings) std::cout << "avviso QML: " << text.toStdString() << std::endl;
    check(warnings.isEmpty(), "nessun avviso dal QML");
    return failures ? 1 : 0;
}
