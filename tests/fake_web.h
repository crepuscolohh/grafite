#pragma once
// Un sito finto su questo computer: http://127.0.0.1:porta/host/percorso risponde come farebbe https://host/percorso.
#include <QHash>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>

class FakeWeb : public QTcpServer {
public:
    QHash<QString, QByteArray> pages; // "host/percorso", oppure "host/percorso?parte della richiesta"
    QStringList asked;
    int slow = 0; // byte per volta, ogni 20 ms; 0 = tutto insieme

    FakeWeb() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (auto *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, this, [this, s] {
                    if (!s->canReadLine()) return;
                    const QString target = QString::fromLatin1(s->readAll().split(' ').value(1)).mid(1);
                    asked << target;
                    QByteArray body = pages.value(target.section('?', 0, 0));
                    for (auto it = pages.cbegin(); it != pages.cend(); ++it)
                        if (it.key().contains('?') && target.startsWith(it.key().section('?', 0, 0) + '?') && target.contains(it.key().section('?', 1))) body = it.value();
                    s->write(QByteArray("HTTP/1.1 ") + (body.isEmpty() ? "404 Not Found" : "200 OK") + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n");
                    send(s, body);
                });
            }
        });
    }
    QString url() const { return QString("http://127.0.0.1:%1").arg(serverPort()); }

private:
    void send(QTcpSocket *s, const QByteArray &rest) {
        s->write(slow ? rest.left(slow) : rest);
        if (!slow || rest.size() <= slow) return s->disconnectFromHost();
        QMetaObject::invokeMethod(s, [this, s, next = rest.mid(slow)] { QThread::msleep(20); if (s->state() == QTcpSocket::ConnectedState) send(s, next); }, Qt::QueuedConnection);
    }
};
