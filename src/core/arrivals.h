#pragma once
#include "core/importer.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QTimer>

namespace grafite {

// Si accorge dei giochi appena scaricati nelle cartelle osservate. Legge solo i file nuovi, e solo qui.
class Arrivals : public QObject {
    Q_OBJECT
public:
    explicit Arrivals(QObject *parent = nullptr);
    // `since`: secondi unix. Ciò che è arrivato prima non viene proposto.
    void watch(const QStringList &folders, qint64 since);
    void stop();
    void setPatience(int milliseconds) { m_soon.setInterval(milliseconds); } // per le prove

    // AppImage, programmi e installer Windows, ROM. Gli script no: quasi mai sono giochi.
    static QList<Candidate> look(const QStringList &folders, qint64 since, const QSet<QString> &seen);

signals:
    void found(const QList<grafite::Candidate> &candidates);

private:
    void check();

    QFileSystemWatcher m_watcher;
    QTimer m_soon;
    QStringList m_folders;
    QSet<QString> m_seen;
    QHash<QString, qint64> m_growing; // la dimensione all'ultimo sguardo: finché cambia, si sta ancora scaricando
    qint64 m_since = 0;
};

} // namespace grafite
