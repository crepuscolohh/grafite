#pragma once
#include <QList>
#include <QString>
#include <QStringList>

namespace grafite {

// Qualcosa che esegue programmi Windows.
struct Runner {
    enum class Type { Wine, Proton };
    QString id;   // "wine", "proton:<folder>"
    QString name; // come lo vede l'utente
    Type type = Type::Wine;
    QString path; // l'eseguibile di wine, o la cartella con lo script `proton`
};

struct Emulator {
    QString id;
    QString name;
    QStringList command;    // vuoto se non è installato
    QStringList extensions; // minuscole, senza il punto
};

struct Gpu {
    QString id;   // "pci-0000_01_00_0", come lo vuole Mesa
    QString name;
    bool nvidia = false; // con il driver di NVIDIA, che si sceglie in un altro modo
};
// Le schede grafiche del computer. Le cartelle si possono cambiare per le prove.
QList<Gpu> findGpus(const QString &drm = QStringLiteral("/sys/class/drm"), const QString &names = QStringLiteral("/usr/share/misc/pci.ids"));

struct Tools {
    QString umu, gamemode, mangohud, gamescope, winetricks;
};

QList<Runner> findRunners(const QString &home, const QStringList &steamRoots, const QStringList &steamLibraryPaths, const QString &ownRunners = {});
// Prima il Proton stabile più recente, poi le altre versioni, poi Wine.
const Runner *defaultRunner(const QList<Runner> &runners);
QList<Emulator> knownEmulators(); // con il comando solo per quelli installati
QStringList romExtensions();
Tools findTools();
// Cerca nel PATH e in ~/.local/bin, /usr/games: una sessione avviata dal menu può non averli.
QString findProgram(const QString &name);

} // namespace grafite
