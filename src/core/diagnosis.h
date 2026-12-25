#pragma once
#include "core/launcher.h"

namespace grafite {

// Un motivo riconosciuto per cui un gioco non parte, con ciò che si può fare.
struct Finding {
    enum class Fix {
        None,
        Environment, // value: NOME=valore da aggiungere alle impostazioni di avvio
        Runner,      // value: id di un'altra versione di Proton o Wine
        Winetricks,  // value: componenti da aggiungere, separati da spazi
        Executable,  // rende il file eseguibile
        NewPrefix,   // sposta nel cestino i file di Windows del gioco, che vengono ricreati
        ChooseFile,  // il file del gioco va scelto di nuovo
        CopyCommand  // value: comando da copiare, perché servono i permessi di amministratore
    };
    QString id;
    QString title, about;
    Fix fix = Fix::None;
    QString value;
    QString clue; // la riga del registro che lo ha rivelato
};

// Cerca nel registro dell'ultimo avvio, e nelle impostazioni, le cause conosciute. Dalla più probabile.
// Se non ne riconosce nessuna e il gioco è per Windows, propone di provare con un'altra versione di Proton.
QList<Finding> diagnose(const Game &game, const LaunchContext &context, const QString &log);

} // namespace grafite
