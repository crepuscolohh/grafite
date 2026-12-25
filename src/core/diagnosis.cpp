#include "core/diagnosis.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

QString tr(const char *text) { return QCoreApplication::translate("Diagnosis", text); }

using Fix = Finding::Fix;
using Re = QRegularExpression;

// Il pacchetto Debian delle librerie che ai giochi mancano più spesso.
QString packageOf(const QString &library) {
    static const QHash<QString, QString> known{
        {u"libSDL2-2.0.so.0"_s, u"libsdl2-2.0-0"_s},   {u"libSDL2_mixer-2.0.so.0"_s, u"libsdl2-mixer-2.0-0"_s},
        {u"libSDL2_image-2.0.so.0"_s, u"libsdl2-image-2.0-0"_s}, {u"libSDL2_ttf-2.0.so.0"_s, u"libsdl2-ttf-2.0-0"_s},
        {u"libSDL-1.2.so.0"_s, u"libsdl1.2debian"_s}, {u"libopenal.so.1"_s, u"libopenal1"_s},
        {u"libGLU.so.1"_s, u"libglu1-mesa"_s},        {u"libGL.so.1"_s, u"libgl1"_s},
        {u"libvulkan.so.1"_s, u"libvulkan1"_s},       {u"libasound.so.2"_s, u"libasound2"_s},
        {u"libpulse.so.0"_s, u"libpulse0"_s},         {u"libcurl.so.4"_s, u"libcurl4"_s},
        {u"libcurl-gnutls.so.4"_s, u"libcurl3-gnutls"_s}, {u"libstdc++.so.6"_s, u"libstdc++6"_s},
        {u"libXss.so.1"_s, u"libxss1"_s},             {u"libXcursor.so.1"_s, u"libxcursor1"_s},
        {u"libXinerama.so.1"_s, u"libxinerama1"_s},   {u"libXrandr.so.2"_s, u"libxrandr2"_s},
        {u"libXi.so.6"_s, u"libxi6"_s},               {u"libgtk-3.so.0"_s, u"libgtk-3-0"_s},
        {u"libgtk-x11-2.0.so.0"_s, u"libgtk2.0-0"_s}, {u"libnss3.so"_s, u"libnss3"_s},
        {u"libvorbisfile.so.3"_s, u"libvorbisfile3"_s}, {u"libtheora.so.0"_s, u"libtheora0"_s},
        {u"libmpg123.so.0"_s, u"libmpg123-0"_s},      {u"libz.so.1"_s, u"zlib1g"_s},
        {u"libudev.so.1"_s, u"libudev1"_s},           {u"libGLEW.so.2.2"_s, u"libglew2.2"_s},
    };
    return known.value(library);
}

// Il componente di Winetricks che contiene una libreria di Windows.
QString verbOf(const QString &dll) {
    const QString d = dll.toLower();
    static const QList<std::pair<Re, QString>> known{
        {Re(u"^(msvcp140|vcruntime140|concrt140|vcomp140|mfc140)"_s), u"vcrun2022"_s},
        {Re(u"^(msvc[pr]120|mfc120)"_s), u"vcrun2013"_s},
        {Re(u"^(msvc[pr]110|mfc110)"_s), u"vcrun2012"_s},
        {Re(u"^(msvc[pr]100|mfc100)"_s), u"vcrun2010"_s},
        {Re(u"^(msvc[pr]90|mfc90)"_s), u"vcrun2008"_s},
        {Re(u"^(msvc[pr]80|mfc80)"_s), u"vcrun2005"_s},
        {Re(u"^d3dx9_"_s), u"d3dx9"_s},
        {Re(u"^d3dx10"_s), u"d3dx10"_s},
        {Re(u"^d3dx11"_s), u"d3dx11_43"_s},
        {Re(u"^d3dcompiler_47"_s), u"d3dcompiler_47"_s},
        {Re(u"^d3dcompiler_43"_s), u"d3dcompiler_43"_s},
        {Re(u"^(xaudio2_|x3daudio|xapofx|xactengine)"_s), u"xact"_s},
        {Re(u"^xinput"_s), u"xinput"_s},
        {Re(u"^physxloader"_s), u"physx"_s},
        {Re(u"^openal32"_s), u"openal"_s},
        {Re(u"^mfc42"_s), u"mfc42"_s},
        {Re(u"^quartz"_s), u"quartz"_s},
    };
    for (const auto &[pattern, verb] : known)
        if (pattern.match(d).hasMatch())
            return verb;
    return {};
}

QString hasVariable(const Game &g, const QString &name) {
    static const Re line(u"(^|[\\s\\n])([A-Z_][A-Z0-9_]*)="_s);
    for (const QString &text : {g.environment, g.launchOptions})
        for (auto it = line.globalMatch(text); it.hasNext();)
            if (it.next().captured(2) == name)
                return name;
    return {};
}

} // namespace

QList<Finding> diagnose(const Game &game, const LaunchContext &context, const QString &log) {
    QList<Finding> out;
    auto add = [&](const QString &id, const QString &title, const QString &about, Fix fix = Fix::None, const QString &value = {}, const QString &clue = {}) {
        for (const auto &f : std::as_const(out))
            if (f.id == id)
                return;
        out << Finding{id, title, about, fix, value, clue.simplified().left(300)};
    };
    // La riga in cui compare un testo, o niente.
    auto line = [&](const Re &pattern) -> std::optional<QRegularExpressionMatch> {
        const auto m = pattern.match(log);
        return m.hasMatch() ? std::optional(m) : std::nullopt;
    };
    auto clueOf = [&](const QRegularExpressionMatch &m) {
        const auto a = log.lastIndexOf(u'\n', qMax<qsizetype>(0, m.capturedStart() - 1)) + 1;
        const auto b = log.indexOf(u'\n', m.capturedEnd());
        return log.mid(a, (b < 0 ? log.size() : b) - a);
    };
    const bool windows = game.kind == Kind::Windows, native = game.kind == Kind::Native;
    const bool file = QFileInfo(game.program).isAbsolute();
    constexpr auto kCase = Re::CaseInsensitiveOption;

    // Le impostazioni, prima ancora del registro
    if (game.kind == Kind::Steam)
        return out; // lo avvia Steam, che ha i suoi registri
    if (file && !QFileInfo::exists(game.program)) {
        add(u"missing"_s, tr("The game's file is not there"), tr("The disk may be unplugged, or the game was moved. If you know where it is now, choose it again."),
            Fix::ChooseFile, {}, game.program);
        return out;
    }
    if (windows && !runnerFor(game, context)) {
        add(u"no-runner"_s, tr("Nothing here can run Windows games"), tr("Install Proton from Steam, or Wine from your distribution's packages."),
            Fix::CopyCommand, u"sudo apt install wine"_s);
        return out;
    }

    // Quello che dice il registro
    if (const auto m = line(Re(u"No space left on device"_s)))
        add(u"space"_s, tr("The disk is full"), tr("The game could not write its files. Free some space and try again."), Fix::None, {}, clueOf(*m));

    static const Re library(u"error while loading shared libraries: ([^\\s:]+): (cannot open shared object file|wrong ELF class)"_s);
    if (const auto m = line(library)) {
        const QString name = m->captured(1), package = packageOf(name);
        if (name.startsWith(u"libfuse"))
            add(u"fuse"_s, tr("This AppImage needs a system component"), tr("It can also start without it, by unpacking itself each time."),
                Fix::Environment, u"APPIMAGE_EXTRACT_AND_RUN=1"_s, clueOf(*m));
        else if (!package.isEmpty())
            add(u"library"_s, tr("The library %1 is missing").arg(name), tr("Install its package with this command, then try again."),
                Fix::CopyCommand, u"sudo apt install "_s + package, clueOf(*m));
        else
            add(u"library"_s, tr("The library %1 is missing").arg(name), tr("Look for the package that contains it, or for a version of the game made for your distribution."),
                Fix::None, {}, clueOf(*m));
    }
    static const Re fuse(u"(libfuse\\.so\\.2|AppImages require FUSE|fusermount: )"_s);
    if (const auto m = line(fuse))
        add(u"fuse"_s, tr("This AppImage needs a system component"), tr("It can also start without it, by unpacking itself each time."),
            Fix::Environment, u"APPIMAGE_EXTRACT_AND_RUN=1"_s, clueOf(*m));
    static const Re sandbox(u"(The SUID sandbox helper binary was found, but is not configured correctly|No usable sandbox!)"_s);
    if (const auto m = line(sandbox); m && native)
        add(u"sandbox"_s, tr("The system blocks the game's own protection"), tr("Games made with web technology need a permission that recent distributions deny. Adding --no-sandbox to the arguments usually works, but gives up that protection: do it only for games you trust."),
            Fix::None, {}, clueOf(*m));
    static const Re glibc(u"version [`'](GLIBC|GLIBCXX)_([0-9.]+)' not found"_s);
    if (const auto m = line(glibc))
        add(u"glibc"_s, tr("The game was made for a newer system"), tr("It needs %1 %2, which your distribution does not have yet. Look for an older version, an AppImage, or the Windows version.").arg(m->captured(1), m->captured(2)),
            Fix::None, {}, clueOf(*m));
    if (const auto m = line(Re(u"Exec format error|cannot execute binary file"_s)))
        add(u"architecture"_s, tr("The game is made for another kind of processor"), tr("Look for the version for your computer, usually called x86_64 or amd64."), Fix::None, {}, clueOf(*m));

    static const Re noVulkan(u"(VK_ERROR_INCOMPATIBLE_DRIVER|vkCreateInstance failed|Failed to create Vulkan instance|DXVK: No adapters found|Failed to load libvulkan|failed to load vulkan|Vulkan is not supported)"_s, kCase);
    if (const auto m = line(noVulkan)) {
        if (windows && hasVariable(game, u"PROTON_USE_WINED3D"_s).isEmpty())
            add(u"vulkan"_s, tr("The graphics card does not offer Vulkan"), tr("Proton needs it for most games. The older way, slower but more compatible, may work. Updating the graphics drivers is the best cure."),
                Fix::Environment, u"PROTON_USE_WINED3D=1"_s, clueOf(*m));
        else
            add(u"vulkan"_s, tr("The graphics card does not offer Vulkan"), tr("Install the drivers with this command. For NVIDIA cards use the driver manager of your distribution instead."),
                Fix::CopyCommand, u"sudo apt install mesa-vulkan-drivers"_s, clueOf(*m));
    }

    if (windows) {
        static const Re brokenPrefix(u"(could not load kernel32\\.dll|is a (32|64)-bit (installation|prefix), it cannot be used|wineserver: .* is not owned by you|failed to load .*ntdll)"_s, kCase);
        if (const auto m = line(brokenPrefix))
            add(u"prefix"_s, tr("The Windows files of this game are damaged"), tr("They can be created again from scratch. The old ones go to the trash, with any saved games in them."),
                Fix::NewPrefix, {}, clueOf(*m));
        if (const auto m = line(Re(u"wine32 is missing|it looks like wine32"_s, kCase)))
            add(u"wine32"_s, tr("Wine is missing its 32-bit half"), tr("Older games need it. Install it with this command."),
                Fix::CopyCommand, u"sudo dpkg --add-architecture i386 && sudo apt update && sudo apt install wine32"_s, clueOf(*m));
        // Una riga per ogni DLL: contano solo quelle che un componente può aggiungere.
        static const Re dll(u"(?:import_dll|loader_init|build_module)[^\\n]*?Library ([A-Za-z0-9_.+-]+\\.dll) \\(which is needed by"_s, kCase);
        QStringList verbs, names;
        QString clue;
        for (auto it = dll.globalMatch(log); it.hasNext();) {
            const auto m = it.next();
            const QString verb = verbOf(m.captured(1));
            if (verb.isEmpty() || verbs.contains(verb))
                continue;
            verbs << verb;
            names << m.captured(1);
            if (clue.isEmpty())
                clue = clueOf(m);
        }
        if (!verbs.isEmpty())
            add(u"dll"_s, tr("Some Windows components are missing"), tr("The game asks for %1. Winetricks can add what is missing.").arg(names.join(u", "_s)),
                context.tools.winetricks.isEmpty() && context.tools.umu.isEmpty() ? Fix::CopyCommand : Fix::Winetricks,
                context.tools.winetricks.isEmpty() && context.tools.umu.isEmpty() ? u"sudo apt install winetricks"_s : verbs.join(u' '), clue);
        static const Re dotnet(u"(mscoree[^\\n]*(not found|could not load)|Wine Mono is not installed|requires \\.NET)"_s, kCase);
        if (const auto m = line(dotnet))
            add(u"dotnet"_s, tr("The game needs .NET"), tr("Winetricks can add it. It takes a few minutes and opens Microsoft's installer."),
                context.tools.winetricks.isEmpty() && context.tools.umu.isEmpty() ? Fix::None : Fix::Winetricks, u"dotnet48"_s, clueOf(*m));
        static const Re cheat(u"(EasyAntiCheat|BattlEye|BEService|EAC_launcher)"_s, kCase);
        if (const auto m = line(cheat))
            add(u"anticheat"_s, tr("The game uses an anti-cheat"), tr("It works here only if the developers turned on Linux support. The site areweanticheatyet.com lists the games that did."), Fix::None, {}, clueOf(*m));
    }

    if (native && file && !QFileInfo(game.program).isExecutable())
        add(u"permission"_s, tr("The file is not allowed to run"), tr("Downloaded files often lack this permission. Grafite can give it."), Fix::Executable, {}, game.program);
    else if (const auto m = line(Re(u"Permission denied"_s)); m && native && out.isEmpty())
        add(u"denied"_s, tr("The game cannot use one of its files"), tr("Check who owns the game's folder, and that its disk was not mounted with the “noexec” option."), Fix::None, {}, clueOf(*m));

    static const Re display(u"(cannot open display|no DISPLAY environment|Could not connect to display|SDL_Init failed: No available video device)"_s, kCase);
    if (const auto m = line(display))
        add(u"display"_s, tr("The game cannot reach the screen"), tr("Old games need X11. On Wayland, check that the “xwayland” package is installed."), Fix::CopyCommand, u"sudo apt install xwayland"_s, clueOf(*m));

    // Nessuna causa certa: con i giochi Windows cambiare versione di Proton risolve spesso.
    if (windows && out.isEmpty()) {
        const Runner *now = runnerFor(game, context);
        for (const auto &r : context.runners)
            if (now && r.id != now->id) {
                add(u"runner"_s, tr("Try another version of Proton"), tr("Nothing in the log explains it. This game now runs with %1: %2 may work better.").arg(now->name, r.name), Fix::Runner, r.id);
                break;
            }
    }
    return out;
}

} // namespace grafite
