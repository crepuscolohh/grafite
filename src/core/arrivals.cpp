#include "core/arrivals.h"

#include "core/background.h"

#include <QDateTime>
#include <QDir>

namespace grafite {
using namespace Qt::StringLiterals;

Arrivals::Arrivals(QObject *parent) : QObject(parent) {
    m_soon.setSingleShot(true);
    m_soon.setInterval(2500);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_soon, qOverload<>(&QTimer::start));
    connect(&m_soon, &QTimer::timeout, this, &Arrivals::check);
}

void Arrivals::stop() {
    m_soon.stop();
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    m_folders.clear();
    m_growing.clear();
}

void Arrivals::watch(const QStringList &folders, qint64 since) {
    stop();
    for (const auto &f : folders)
        if (QFileInfo(f).isDir())
            m_folders << f;
    m_since = since;
    if (m_folders.isEmpty())
        return;
    m_watcher.addPaths(m_folders);
    m_soon.start();
}

QList<Candidate> Arrivals::look(const QStringList &folders, qint64 since, const QSet<QString> &seen) {
    QList<Candidate> out;
    static const QStringList unfinished{u"part"_s, u"crdownload"_s, u"download"_s, u"tmp"_s, u"partial"_s, u"aria2"_s, u"opdownload"_s};
    for (const auto &folder : folders)
        for (const auto &f : QDir(folder).entryInfoList(QDir::Files | QDir::Readable, QDir::Time)) {
            // La data di modifica può essere quella del server: conta quando il file è comparso qui.
            const qint64 here = qMax(f.metadataChangeTime().toSecsSinceEpoch(), f.lastModified().toSecsSinceEpoch());
            const QString path = f.absoluteFilePath();
            if (here < since || !f.size() || seen.contains(path) || unfinished.contains(f.suffix().toLower()) ||
                QFileInfo::exists(path + u".part"_s) || QFileInfo::exists(path + u".aria2"_s))
                continue;
            const FileType type = detectFile(path);
            if (type == FileType::AppImage || type == FileType::Windows || type == FileType::Rom)
                out << Candidate{path, titleFromPath(path), type, 0};
        }
    return out;
}

void Arrivals::check() {
    const QStringList folders = m_folders;
    if (folders.isEmpty())
        return;
    inBackground(this, [folders, since = m_since, seen = m_seen] { return look(folders, since, seen); }, [this, folders](const QList<Candidate> &all) {
        if (folders != m_folders)
            return; // nel frattempo sono cambiate le cartelle
        QList<Candidate> ready;
        bool waiting = false;
        for (const auto &c : all) {
            const qint64 size = QFileInfo(c.path).size();
            if (m_growing.value(c.path, -1) == size) {
                ready << c;
                m_seen << c.path;
                m_growing.remove(c.path);
            } else {
                m_growing.insert(c.path, size);
                waiting = true;
            }
        }
        if (waiting)
            m_soon.start();
        if (!ready.isEmpty())
            emit found(ready);
    });
}

} // namespace grafite
