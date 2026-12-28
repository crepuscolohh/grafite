#pragma once
#include "core/game.h"
#include "core/vdf.h"

namespace grafite {

// I giochi che un altro launcher ha già su questo computer. I suoi file vengono solo letti.
struct ForeignLibrary {
    QString name;      // "Lutris"
    QList<Game> games; // pronti da aggiungere, con prefix, argomenti e ore
    int left = 0;      // quelli che non si possono portare: partono solo dal loro launcher o dal loro negozio
};
QList<ForeignLibrary> findForeignLibraries(const QString &home, const QStringList &steamRoots);

// Quel poco di YAML che scrivono questi programmi: chiavi annidate con i rientri, un valore per riga.
VdfNode parseSimpleYaml(const QString &text);

} // namespace grafite
