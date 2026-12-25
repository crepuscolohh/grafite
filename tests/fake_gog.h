#pragma once
#include <QHash>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>

// Un GOG in miniatura: due pagine di libreria, versioni e copertine.
class FakeGog : public QTcpServer {
public:
    bool update = false, expired = false;
    QStringList asked;
    QHash<QString, QByteArray> images;
    FakeGog() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                const QByteArray request = s->readAll();
                const QString path = QString::fromLatin1(request.split(' ').value(1));
                asked << path;
                const bool mine = request.toLower().contains("authorization: bearer gog-token");
                QByteArray body = "{}", status = "200 OK";
                if ((path.startsWith("/account") || path.startsWith("/userData")) && (!mine || expired)) status = "302 Found\r\nLocation: /login";
                else if (path.startsWith("/userData")) body = R"({"username":"Prova"})";
                else if (path.contains("page=1")) body = R"({"totalPages":2,"products":[{"id":1,"title":"Gog Windows","worksOn":{"Windows":true,"Mac":true,"Linux":false}},
                    {"id":2,"title":"Gog Slow","worksOn":{"Windows":true}},{"id":7,"title":"Solo Mac","worksOn":{"Mac":true}}]})";
                else if (path.contains("page=2")) body = R"({"totalPages":2,"products":[{"id":5,"title":"Gog: Linux/Nativo","worksOn":{"Windows":true,"Linux":true}},
                    {"id":3,"title":"Gog Dies","worksOn":{"Windows":true}},{"id":4,"title":"Gog Full","worksOn":{"Windows":true}}]})";
                else if (path.contains("/builds")) body = QByteArray(R"({"items":[{"build_id":"999","branch":"beta"},{"build_id":")") + (update ? "200" : "100") + R"(","branch":null}]})";
                else if (path.startsWith("/products")) body = QByteArray(R"({"downloads":{"installers":[{"os":"windows","language":"en","version":"9"},{"os":"linux","language":"en","version":")") + (update ? "1.6" : "1.5") + R"("}]}})";
                else if (path.startsWith("/platforms")) body = R"({"game":{"vertical_cover":{"url_format":"https://images.gog.com/abc{formatter}.{ext}?namespace=gamesdb"}}})";
                else if (images.contains(path)) body = images[path];
                s->write("HTTP/1.1 " + status + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                s->disconnectFromHost();
            });
        });
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }
};
