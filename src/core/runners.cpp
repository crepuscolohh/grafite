#include "core/runners.h"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace grafite {

QString findProgram(const QString &name) {
    const QString found = QStandardPaths::findExecutable(name);
    if (!found.isEmpty())
        return found;
    return QStandardPaths::findExecutable(name, {QDir::homePath() + QStringLiteral("/.local/bin"),
                                                 QStringLiteral("/usr/local/bin"), QStringLiteral("/usr/games"),
                                                 QStringLiteral("/usr/local/games"), QStringLiteral("/usr/bin")});
}

QList<Runner> findRunners(const QString &home, const QStringList &steamRoots, const QStringList &libraryPaths) {
    QStringList parents;
    for (const auto &root : steamRoots)
        parents << root + QStringLiteral("/compatibilitytools.d");
    parents << home + QStringLiteral("/.local/share/Steam/compatibilitytools.d")
            << home + QStringLiteral("/.steam/root/compatibilitytools.d")
            << QStringLiteral("/usr/share/steam/compatibilitytools.d")
            << QStringLiteral("/usr/local/share/steam/compatibilitytools.d");
    for (const auto &lib : libraryPaths)
        parents << lib + QStringLiteral("/steamapps/common");

    QList<Runner> out;
    QSet<QString> seen;
    for (const auto &parent : parents) {
        for (const auto &dir : QDir(parent).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString real = dir.canonicalFilePath();
            if (seen.contains(real) || !QFileInfo::exists(real + QStringLiteral("/proton")))
                continue;
            seen << real;
            out << Runner{QStringLiteral("proton:") + real, dir.fileName(), Runner::Type::Proton, real};
        }
    }
    QCollator byVersion;
    byVersion.setNumericMode(true);
    auto rank = [](const Runner &r) { // prima le versioni stabili di Valve: sono la scelta più sicura
        const bool valve = r.name.startsWith(u"Proton ");
        if (valve && r.name.size() > 7 && r.name[7].isDigit()) return 0;
        if (r.name.startsWith(u"UMU-Proton") || r.name.startsWith(u"GE-Proton")) return 1;
        return valve ? 2 : 3;
    };
    std::sort(out.begin(), out.end(), [&](const Runner &a, const Runner &b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : byVersion.compare(a.name, b.name) > 0;
    });
    if (const QString wine = findProgram(QStringLiteral("wine")); !wine.isEmpty())
        out << Runner{QStringLiteral("wine"), QStringLiteral("Wine"), Runner::Type::Wine, wine};
    return out;
}

const Runner *defaultRunner(const QList<Runner> &runners) { return runners.isEmpty() ? nullptr : &runners.first(); }

QList<Emulator> knownEmulators() {
    struct Known {
        const char *id, *name, *binaries, *flatpak, *arguments, *extensions;
    };
    static const Known known[] = {
        {"dolphin", "Dolphin", "dolphin-emu", "org.DolphinEmu.dolphin-emu", "-b -e", "gcm rvz wbfs wia gcz ciso dol"},
        {"pcsx2", "PCSX2", "pcsx2-qt pcsx2", "net.pcsx2.PCSX2", "-batch", "chd iso cso"},
        {"duckstation", "DuckStation", "duckstation-qt duckstation", "org.duckstation.DuckStation", "-batch", "cue pbp chd"},
        {"ppsspp", "PPSSPP", "ppsspp PPSSPPSDL PPSSPPQt", "org.ppsspp.PPSSPP", "", "cso pbp iso"},
        {"rpcs3", "RPCS3", "rpcs3", "net.rpcs3.RPCS3", "--no-gui", "self"},
        {"mgba", "mGBA", "mgba-qt mgba", "io.mgba.mGBA", "-f", "gba gbc gb"},
        {"melonds", "melonDS", "melonDS", "net.kuribo64.melonDS", "-f", "nds dsi"},
        {"azahar", "Azahar", "azahar", "org.azahar_emu.Azahar", "", "3ds cci cxi 3dsx"},
        {"cemu", "Cemu", "cemu Cemu", "info.cemu.Cemu", "-g", "wud wux wua rpx"},
        {"snes9x", "Snes9x", "snes9x-gtk snes9x", "com.snes9x.Snes9x", "", "sfc smc"},
        {"mupen64plus", "Mupen64Plus", "mupen64plus", "com.github.Rosalie241.RMG", "", "n64 z64 v64"},
        {"fceux", "FCEUX", "fceux", "", "", "nes fds"},
        {"flycast", "Flycast", "flycast", "org.flycast.Flycast", "", "gdi cdi chd"},
        {"mame", "MAME", "mame", "org.mamedev.MAME", "", ""},
        {"dosbox", "DOSBox", "dosbox-staging dosbox-x dosbox", "io.github.dosbox-staging", "", "conf"},
        {"scummvm", "ScummVM", "scummvm", "org.scummvm.ScummVM", "", "scummvm"},
    };
    const auto split = [](const char *s) { return QString::fromLatin1(s).split(u' ', Qt::SkipEmptyParts); };
    QList<Emulator> out;
    for (const auto &k : known) {
        Emulator e{QString::fromLatin1(k.id), QString::fromLatin1(k.name), {}, split(k.extensions)};
        for (const auto &binary : split(k.binaries)) {
            if (const QString path = findProgram(binary); !path.isEmpty()) {
                e.command = QStringList{path} + split(k.arguments);
                break;
            }
        }
        const QString app = QString::fromLatin1(k.flatpak);
        if (e.command.isEmpty() && !app.isEmpty() &&
            (QFileInfo::exists(QStringLiteral("/var/lib/flatpak/app/") + app) ||
             QFileInfo::exists(QDir::homePath() + QStringLiteral("/.local/share/flatpak/app/") + app)))
            e.command = QStringList{QStringLiteral("flatpak"), QStringLiteral("run"), QStringLiteral("--filesystem=host"), app} +
                        split(k.arguments);
        out << e;
    }
    return out;
}

QStringList romExtensions() {
    QStringList out;
    for (const auto &e : knownEmulators())
        out << e.extensions;
    out.removeAll(QStringLiteral("conf"));
    out.removeDuplicates();
    return out;
}

Tools findTools() {
    return {findProgram(QStringLiteral("umu-run")), findProgram(QStringLiteral("gamemoderun")),
            findProgram(QStringLiteral("mangohud")), findProgram(QStringLiteral("gamescope")),
            findProgram(QStringLiteral("winetricks"))};
}

} // namespace grafite
