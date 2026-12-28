#pragma once
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace grafite {

struct Disk {
    QString path; // dove è collegato
    QString name;
    qint64 total = 0, free = 0;
};
QList<Disk> disksOf(const QStringList &paths); // i dischi su cui stanno queste cartelle, senza ripetizioni

qint64 folderBytes(const QString &path); // lenta; i collegamenti non si seguono

// Cartelle di Windows (prefix) rimaste da giochi che nella libreria non ci sono più.
struct Leftover {
    QString name, path;
    qint64 bytes = 0, changed = 0;
};
QList<Leftover> findLeftovers(const QString &prefixRoot, const QSet<QString> &wanted); // lenta. wanted: i percorsi ancora in uso

} // namespace grafite
