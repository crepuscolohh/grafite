#pragma once
#include "core/game.h"

#include <optional>

namespace grafite {

struct DesktopEntry {
    QString id; // "org.example.Game.desktop"
    QString path;
    QString name;
    QString exec;
    QString workingDir;
    QString icon;
    QStringList categories;
    bool terminal = false;
    bool visible = true;
};

// Cartelle che possono contenere voci di menu, dalla più importante.
QStringList applicationDirs();
std::optional<DesktopEntry> readDesktopEntry(const QString &path, const QString &language);
// Il comando di una riga Exec, senza codici come %U.
QStringList execWords(const QString &exec);
// I giochi del menu, senza launcher, emulatori e collegamenti a giochi Steam.
QList<Game> scanMenu(const QStringList &dirs, const QString &language);

} // namespace grafite
