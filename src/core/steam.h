#pragma once
#include "core/game.h"

#include <QHash>
#include <QSet>

namespace grafite {

struct SteamInstall {
    QString root;        // la cartella con steamapps/ e appcache/
    QString label;       // "Steam", "Steam (Flatpak)", "Steam (Snap)"
    QStringList command; // come avviare questo Steam
};

struct SteamLibrary {
    QString path;
    bool mounted = false;
    QSet<QString> appIds; // ciò che Steam vi ha registrato, anche a disco scollegato
};

struct SteamAppInfo {
    QString name;
    QString type; // minuscolo: game, demo, application, tool, config, dlc...
};

struct SteamPlayInfo {
    qint64 seconds = 0;
    qint64 lastPlayed = 0;
};

QList<SteamInstall> findSteamInstalls(const QString &home);
QList<SteamLibrary> steamLibraries(const QString &root);
QHash<QString, SteamAppInfo> steamAppInfo(const QString &root);
QHash<QString, SteamPlayInfo> steamPlayInfo(const QString &root);
void applySteamArtwork(const QString &root, Game &game);

// Giochi installati, giochi su dischi scollegati e giochi già giocati ma ora non installati.
QList<Game> scanSteam(const SteamInstall &install);

QString steamGameId(const QString &appId);

} // namespace grafite
