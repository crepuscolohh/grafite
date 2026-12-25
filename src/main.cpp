#include "ui/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQuickWindow>
#include <QStandardPaths>
#include <unistd.h>

using namespace grafite;

int main(int argc, char **argv) {
    QCoreApplication::setApplicationName(QStringLiteral("grafite"));
    QCoreApplication::setApplicationVersion(QStringLiteral(GRAFITE_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Grafite"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.grafite"));
    QApplication app(argc, argv);
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("io.github.grafite"),
                                                 QIcon(QStringLiteral(":/packaging/io.github.grafite.svg"))));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("All your games in one place."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("run <id>"), QStringLiteral("Start a game of the library."), QStringLiteral("[run <id>]"));
    parser.process(app);
    const QStringList words = parser.positionalArguments();
    const QString gameId = words.size() == 2 && words[0] == u"run" ? words[1] : QString();
    if (!words.isEmpty() && gameId.isEmpty())
        parser.showHelp(1);

    // Una sola finestra: un secondo avvio passa la richiesta a quella già aperta.
    const QString name = QStringLiteral("grafite-%1").arg(getuid());
    QLocalSocket other;
    other.connectToServer(name);
    if (other.waitForConnected(300)) {
        other.write((gameId.isEmpty() ? QStringLiteral("show") : gameId).toUtf8());
        other.waitForBytesWritten(1000);
        other.disconnectFromServer();
        return 0;
    }
    QLocalServer::removeServer(name); // resto di una chiusura improvvisa
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    server.listen(name);

    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/grafite");
    Application grafite(data, QDir::homePath());
    if (!grafite.controller().database().isOpen()) {
        qCritical("Cannot open the library in %s: %s", qPrintable(data), qPrintable(grafite.controller().database().lastError()));
        return 1;
    }
    if (!grafite.load())
        return 1;

    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (auto *client = server.nextPendingConnection()) {
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            QObject::connect(client, &QLocalSocket::readyRead, &app, [&, client] {
                const QString request = QString::fromUtf8(client->readAll());
                if (request != u"show")
                    return grafite.controller().play(request);
                if (auto *w = grafite.window()) {
                    if (w->visibility() == QWindow::Minimized)
                        w->showNormal();
                    w->raise();
                    w->requestActivate();
                }
            });
        }
    });

    if (!gameId.isEmpty())
        QObject::connect(&grafite.controller(), &Controller::systemChanged, &app,
                         [&] { grafite.controller().play(gameId); }, Qt::SingleShotConnection);
    grafite.start();
    return app.exec();
}
