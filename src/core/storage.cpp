#include "core/storage.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QStorageInfo>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;

QList<Disk> disksOf(const QStringList &paths) {
    QList<Disk> out;
    QSet<QString> seen;
    for (QString path : paths) {
        while (!path.isEmpty() && path != u"/" && !QFileInfo::exists(path)) // la cartella dei giochi può non esserci ancora
            path = QFileInfo(path).path();
        const QStorageInfo s(path);
        if (path.isEmpty() || !s.isValid() || !s.isReady() || s.bytesTotal() <= 0 || seen.contains(s.rootPath()))
            continue;
        seen << s.rootPath();
        out << Disk{s.rootPath(), s.name().isEmpty() ? (s.isRoot() ? QString() : QFileInfo(s.rootPath()).fileName()) : s.name(), s.bytesTotal(), s.bytesAvailable()};
    }
    return out;
}

qint64 folderBytes(const QString &path) {
    qint64 sum = 0;
    for (QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::System | QDir::NoSymLinks, QDirIterator::Subdirectories); it.hasNext();) {
        it.next();
        sum += it.fileInfo().size();
    }
    return sum;
}

QList<Leftover> findLeftovers(const QString &root, const QSet<QString> &wanted) {
    QList<Leftover> out;
    for (const auto &d : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        const QString path = d.filePath();
        const bool prefix = QFileInfo::exists(path + u"/drive_c"_s) || QFileInfo::exists(path + u"/pfx/drive_c"_s);
        // Ciò che non è una cartella di Windows non è roba di Grafite: non si tocca.
        if (!prefix || std::any_of(wanted.begin(), wanted.end(), [&](const QString &w) { return w == path || w.startsWith(path + u'/'); }))
            continue;
        out << Leftover{d.fileName(), path, folderBytes(path), d.lastModified().toSecsSinceEpoch()};
    }
    std::sort(out.begin(), out.end(), [](const Leftover &a, const Leftover &b) { return a.bytes > b.bytes; });
    return out;
}

} // namespace grafite
