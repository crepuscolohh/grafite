#include "core/importer.h"

#include "core/runners.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace grafite {
namespace {

using Re = QRegularExpression;
constexpr auto kCase = Re::CaseInsensitiveOption;

QString baseName(const QFileInfo &f) {
    static const QSet<QString> known{
        QStringLiteral("exe"), QStringLiteral("msi"), QStringLiteral("bat"), QStringLiteral("cmd"), QStringLiteral("lnk"),
        QStringLiteral("sh"), QStringLiteral("run"), QStringLiteral("bin"), QStringLiteral("appimage"),
        QStringLiteral("x86_64"), QStringLiteral("x86"), QStringLiteral("x64")};
    const QString suffix = f.suffix().toLower();
    // Altrimenti "Gioco v1.2" perderebbe l'ultima parte.
    return known.contains(suffix) || romExtensions().contains(suffix) ? f.completeBaseName() : f.fileName();
}

bool isGeneric(const QString &name) {
    static const Re generic(QStringLiteral("^(game|launcher|launch|start|run|play|app|apprun|main|client|bin|binaries|win(32|64)?|"
                                           "linux(32|64)?|x(86|64)|x86_64|release|build|dist|shipping|setup|install|installer|"
                                           "nw|electron|start[-_ ]?game|rungame)$"),
                            kCase);
    return generic.match(name.trimmed()).hasMatch();
}

QString compact(QString s) {
    static const Re other(QStringLiteral("[^a-z0-9]"));
    return s.toLower().remove(other);
}

bool isHelper(const QString &name) {
    static const Re helper(QStringLiteral("(^unins|uninstall|crash|redist|vcredist|vc_redist|dxsetup|dxwebsetup|dotnet|directx|"
                                          "oalinst|physx|easyanticheat|eac_launcher|beservice|battleye|cefprocess|"
                                          "subprocess|helper|updater|reporter|register|activation|^7z|ffmpeg|^python|"
                                          "^notification_helper|unitycrashhandler)"),
                           kCase);
    return helper.match(name).hasMatch();
}

int score(const QFileInfo &f, FileType type, const QString &root, int depth) {
    const QString base = baseName(f);
    int s = 40 - 12 * depth;
    const QString a = compact(base), b = compact(QFileInfo(root).fileName());
    if (!a.isEmpty() && !b.isEmpty() && (a.contains(b) || b.contains(a)))
        s += 40;
    if (QFileInfo::exists(f.absolutePath() + u'/' + base + QStringLiteral("_Data"))) // Unity
        s += 50;
    s += int(2 * std::log2(1.0 + double(f.size()) / (1024 * 1024)));
    switch (type) {
    case FileType::Native: s += 15; break;
    case FileType::AppImage: s += 25; break;
    case FileType::Script: s += isGeneric(base) ? 45 : 5; break; // di solito start.sh prepara il gioco
    default: break;
    }
    static const Re secondary(QStringLiteral("(config|settings|editor|server|benchmark|tool|setup|install)"), kCase);
    if (secondary.match(base).hasMatch())
        s -= 40;
    return s;
}

} // namespace

FileType detectFile(const QString &path) {
    const QFileInfo info(path);
    QFile f(path);
    if (!info.isFile() || !f.open(QIODevice::ReadOnly))
        return FileType::Unknown;
    const QByteArray head = f.read(64);
    const QString suffix = info.suffix().toLower();
    if (head.startsWith("\x7f" "ELF")) {
        if (head.mid(8, 2) == "AI" || suffix == u"appimage")
            return FileType::AppImage;
        static const Re library(QStringLiteral("\\.so(\\.|$)"));
        const quint8 type = head.size() > 17 ? quint8(head[16]) : 0; // 2 = eseguibile, 3 = anche librerie
        return library.match(info.fileName()).hasMatch() || (type != 2 && type != 3) ? FileType::Unknown : FileType::Native;
    }
    if (head.startsWith("MZ"))
        return suffix == u"dll" ? FileType::Unknown : FileType::Windows;
    if (suffix == u"msi" || suffix == u"bat" || suffix == u"cmd" || suffix == u"lnk")
        return FileType::Windows;
    if (head.startsWith("#!"))
        return FileType::Script;
    if (suffix == u"zip" || suffix == u"7z" || suffix == u"rar" || suffix == u"gz" || suffix == u"xz" || suffix == u"zst" ||
        suffix == u"bz2" || suffix == u"tar")
        return FileType::Archive;
    if (romExtensions().contains(suffix))
        return FileType::Rom;
    return suffix == u"sh" ? FileType::Script : FileType::Unknown;
}

bool looksLikeInstaller(const QString &path) {
    static const Re installer(QStringLiteral("(^|[^a-z])(setup|install|installer)([^a-z]|$)"), kCase);
    const QFileInfo f(path);
    return f.suffix().toLower() == u"msi" || installer.match(baseName(f)).hasMatch();
}

QString titleFromPath(const QString &path) {
    QFileInfo f(path);
    QString name = baseName(f);
    static const Re unreal(QStringLiteral("-(Win64|Win32|Linux|WinGDK)(-Shipping)?$"), kCase);
    name.remove(unreal);
    // "Hollow Knight/bin/start.sh" è Hollow Knight, non "start".
    QDir dir = f.absoluteDir();
    while (isGeneric(name) && !dir.isRoot() && dir.absolutePath() != QDir::homePath()) {
        name = dir.dirName();
        dir.setPath(QFileInfo(dir.absolutePath()).absolutePath());
    }
    static const Re tags(QStringLiteral("[\\[(][^\\])]*[\\])]"));
    static const Re version(QStringLiteral("[ _.-]v?\\d+([._]\\d+)+[a-z]?(?=$|[ _.-])|[ _-]v\\d+(?=$|[ _.-])"), kCase);
    static const Re platform(QStringLiteral("(?<=[ _.-])(x86_64|x86|amd64|i[36]86|x64|win(dows)?(32|64)?|linux(32|64)?|"
                                            "setup|installer|install|portable|appimage)(?=$|[ _.-])"),
                             kCase);
    static const Re leading(QStringLiteral("^(setup|installer|install)[ _.-]+"), kCase);
    static const Re camel(QStringLiteral("(?<=[a-z])(?=[A-Z][a-z])"));
    static const Re blanks(QStringLiteral("[ _]+|(?<! )[.-](?! )"));
    QString title = name;
    title.remove(tags).remove(leading).remove(version).remove(platform);
    title.replace(blanks, QStringLiteral(" ")).replace(camel, QStringLiteral(" "));
    title = title.simplified();
    while (title.endsWith(u'-') || title.endsWith(u'.'))
        title.chop(1);
    title = title.trimmed();
    if (title.isEmpty())
        return name;
    if (title == title.toLower())
        title[0] = title[0].toUpper();
    return title;
}

std::optional<Game> gameFromFile(const QString &path) {
    const FileType type = detectFile(path);
    if (type == FileType::Unknown || type == FileType::Archive)
        return std::nullopt;
    const QFileInfo f(path);
    Game g;
    g.id = QStringLiteral("manual:") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    g.source = Source::Manual;
    g.sourceId = g.id.mid(7);
    g.kind = type == FileType::Windows ? Kind::Windows : type == FileType::Rom ? Kind::Rom : Kind::Native;
    g.title = titleFromPath(path);
    g.program = f.absoluteFilePath();
    g.installDir = f.absolutePath();
    g.addedAt = QDateTime::currentSecsSinceEpoch();
    return g;
}

bool makeExecutable(const QString &path) {
    QFile f(path);
    if (QFileInfo(path).isExecutable())
        return true;
    return f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
}

QList<Candidate> programsIn(const QString &root, int maxDepth) {
    QList<Candidate> out;
    int looked = 0;
    auto walk = [&](auto &&self, const QString &dir, int depth) -> void {
        for (const auto &f : QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name)) {
            if (++looked > 20000) // qualcuno ha scelto l'intero disco
                return;
            if (f.isDir()) {
                if (depth < maxDepth)
                    self(self, f.filePath(), depth + 1);
                continue;
            }
            const QString suffix = f.suffix().toLower();
            const bool plausible = suffix.isEmpty() || suffix == u"exe" || suffix == u"sh" || suffix == u"appimage" ||
                                   suffix == u"bat" || suffix == u"x86_64" || suffix == u"x86" || suffix == u"bin" ||
                                   suffix == u"run" || suffix == u"x64" || romExtensions().contains(suffix) || f.isExecutable();
            if (!plausible || isHelper(f.fileName()))
                continue;
            const FileType type = detectFile(f.filePath());
            if (type == FileType::Unknown || type == FileType::Archive || (type == FileType::Script && depth > 1) ||
                (type == FileType::Script && suffix != u"sh" && !f.isExecutable()))
                continue;
            out << Candidate{f.filePath(), titleFromPath(f.filePath()), type, score(f, type, root, depth)};
        }
    };
    walk(walk, root, 0);
    std::stable_sort(out.begin(), out.end(), [](const Candidate &a, const Candidate &b) { return a.score > b.score; });
    return out;
}

QList<Candidate> scanGameFolder(const QString &dir) {
    QList<Candidate> out;
    for (const auto &f : QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (f.isDir()) {
            const auto programs = programsIn(f.filePath(), 3);
            if (programs.isEmpty())
                continue;
            Candidate best = programs.first();
            const bool rom = best.type == FileType::Rom;
            if (rom) { // una cartella di ROM contiene tanti giochi, non uno
                for (const auto &p : programs)
                    if (p.type == FileType::Rom)
                        out << p;
                continue;
            }
            best.title = titleFromPath(f.filePath() + QStringLiteral("/game"));
            out << best;
        } else if (!isHelper(f.fileName())) {
            const FileType type = detectFile(f.filePath());
            if (type != FileType::Unknown && type != FileType::Archive && type != FileType::Script)
                out << Candidate{f.filePath(), titleFromPath(f.filePath()), type, 0};
        }
    }
    return out;
}

} // namespace grafite
