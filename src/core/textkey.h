#pragma once
#include <QString>

namespace grafite {

// Minuscolo e senza accenti, così "pokemon" trova "Pokémon".
QString searchKey(const QString &text);

} // namespace grafite
