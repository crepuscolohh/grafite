#include "core/desktopentries.h"

#include "core/shellwords.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

namespace grafite {
namespace {

QString unescape(const QString &v) {
    QString out;
    for (qsizetype i = 0; i < v.size(); ++i) {
        if (v[i] != u'\\' || i + 1 == v.size()) {
            out += v[i];
            continue;
        }
        const QChar c = v[++i];
        if (c == u's') out += u' ';
        else if (c == u'n') out += u'\n';
        else if (c == u't') out += u'\t';
        else if (c == u'\\') out += u'\\';
        else out += QString(u'\\') + c;
    }
    return out;
}

// Programmi nella categoria Game che gestiscono giochi ma non lo sono.
bool isLauncher(const DesktopEntry &e) {
    static const QRegularExpression names(
        QStringLiteral("(^|[.\\-_])(steam|lutris|heroic|heroicgameslauncher|bottles|itch|minigalaxy|playonlinux4?|gamehub|"
                       "cartridges|grafite|epic-games-launcher|protonup|protonup-qt|protonplus|faugus-launcher|rare|"
                       "gamemode|mangohud|goverlay|winetricks|protontricks|retroarch|pegasus-frontend|es-de)([.\\-_]|$)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QSet<QString> categories{QStringLiteral("Emulator"), QStringLiteral("PackageManager")};
    for (const auto &c : e.categories)
        if (categories.contains(c))
            return true;
    QString id = e.id;
    id.chop(8);
    return e.exec.contains(u"steam://") || id.startsWith(u"grafite-") || names.match(id).hasMatch();
}

} // namespace

QStringList applicationDirs() {
    QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    dirs << QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications")
         << QStringLiteral("/var/lib/flatpak/exports/share/applications")
         << QStringLiteral("/var/lib/snapd/desktop/applications") << QStringLiteral("/usr/local/share/applications")
         << QStringLiteral("/usr/share/applications");
    dirs.removeDuplicates();
    return dirs;
}

std::optional<DesktopEntry> readDesktopEntry(const QString &path, const QString &language) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024)
        return std::nullopt;
    DesktopEntry e;
    e.path = path;
    e.id = QFileInfo(path).fileName();
    const QString localName = QStringLiteral("Name[%1]").arg(language);
    QString type, tryExec, localized;
    bool inside = false;
    for (const auto &raw : QString::fromUtf8(f.readAll()).split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.startsWith(u'[')) {
            if (inside)
                break; // le azioni che seguono hanno Name ed Exec propri
            inside = line == u"[Desktop Entry]";
            continue;
        }
        const auto eq = line.indexOf(u'=');
        if (!inside || eq < 1 || line.startsWith(u'#'))
            continue;
        const QString key = line.left(eq).trimmed(), value = unescape(line.mid(eq + 1).trimmed());
        if (key == u"Type") type = value;
        else if (key == u"Name") e.name = value;
        else if (key == localName) localized = value;
        else if (key == u"Exec") e.exec = value;
        else if (key == u"TryExec") tryExec = value;
        else if (key == u"Path") e.workingDir = value;
        else if (key == u"Icon") e.icon = value;
        else if (key == u"Categories") e.categories = value.split(u';', Qt::SkipEmptyParts);
        else if (key == u"Terminal") e.terminal = value == u"true";
        else if ((key == u"NoDisplay" || key == u"Hidden") && value == u"true") e.visible = false;
    }
    if (!localized.isEmpty())
        e.name = localized;
    if (type != u"Application" || e.name.isEmpty())
        return std::nullopt;
    if (!tryExec.isEmpty() && QStandardPaths::findExecutable(tryExec).isEmpty())
        e.visible = false;
    return e;
}

QStringList execWords(const QString &exec) {
    QStringList out;
    for (QString w : splitWords(exec)) {
        if (w == u"@@" || w == u"@@u") // segni aggiunti da Flatpak per inoltrare i file
            continue;
        const bool wasCode = w.size() == 2 && w[0] == u'%' && w[1] != u'%';
        if (wasCode)
            continue;
        static const QRegularExpression codes(QStringLiteral("%[fFuUdDnNickvm]"));
        w.remove(codes);
        out << w.replace(QStringLiteral("%%"), QStringLiteral("%"));
    }
    return out;
}

QList<Game> scanMenu(const QStringList &dirs, const QString &language) {
    QList<Game> out;
    QSet<QString> seen;
    for (const auto &dir : dirs) {
        QDirIterator it(dir, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString id = QDir(dir).relativeFilePath(path).replace(u'/', u'-');
            if (seen.contains(id))
                continue;
            seen << id; // una voce nasconde quelle con lo stesso id nelle cartelle meno importanti
            auto e = readDesktopEntry(path, language);
            if (!e || !e->visible || !e->categories.contains(QStringLiteral("Game")))
                continue;
            e->id = id;
            const QStringList words = execWords(e->exec);
            if (words.isEmpty() || isLauncher(*e))
                continue;
            Game g;
            g.id = QStringLiteral("menu:") + id;
            g.source = Source::Menu;
            g.sourceId = id;
            g.kind = Kind::Native;
            g.title = e->name;
            g.program = words.first();
            g.arguments = joinWords(words.mid(1));
            g.workingDir = e->workingDir;
            g.icon = e->icon;
            g.terminal = e->terminal;
            const bool present = QDir::isAbsolutePath(g.program) ? QFileInfo::exists(g.program)
                                                                 : !QStandardPaths::findExecutable(g.program).isEmpty();
            g.availability = present ? Availability::Installed : Availability::Unavailable;
            out << g;
        }
    }
    return out;
}

} // namespace grafite
