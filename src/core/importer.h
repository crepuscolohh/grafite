#pragma once
#include "core/game.h"

#include <optional>

namespace grafite {

enum class FileType { Unknown, Native, Script, AppImage, Windows, Rom, Archive };

struct Candidate {
    QString path;
    QString title;
    FileType type = FileType::Unknown;
    int score = 0;
};

// Guarda prima il contenuto: i nomi ingannano e molti programmi Linux non hanno estensione.
FileType detectFile(const QString &path);
bool looksLikeInstaller(const QString &path);
QString titleFromPath(const QString &path);
std::optional<Game> gameFromFile(const QString &path);
bool makeExecutable(const QString &path);

// Programmi di una cartella che possono avviare il gioco, dal più probabile. Esclude disinstallatori e runtime.
QList<Candidate> programsIn(const QString &dir, int maxDepth = 4);
// Un gioco per sottocartella, più i file che stanno direttamente nella cartella.
QList<Candidate> scanGameFolder(const QString &dir);

} // namespace grafite
