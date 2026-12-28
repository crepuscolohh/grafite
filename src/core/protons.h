#pragma once
#include <QList>
#include <QString>

namespace grafite {

// Le versioni di Proton scaricate da Grafite, ognuna in una cartella di `dir`.
struct OwnRunner {
    QString name, path;
    qint64 bytes = 0;
};
QList<OwnRunner> ownRunners(const QString &dir); // lenta: misura le cartelle
// Controlla l'impronta (SHA-256 o SHA-512, in esadecimale), estrae e mette al suo posto. Lenta.
// Vuoto, "checksum" se il file non è quello pubblicato, altrimenti l'errore. L'archivio viene tolto comunque.
QString adoptRunner(const QString &archive, const QByteArray &hash, const QString &dir, const QString &name);
bool removeRunner(const QString &dir, const QString &name);

} // namespace grafite
