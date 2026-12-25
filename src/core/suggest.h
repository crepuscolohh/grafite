#pragma once
#include "core/game.h"

namespace grafite {

struct Suggestion {
    enum class Why { Fits, Forgotten, NeverPlayed, KeepGoing, Any };
    QString gameId;
    Why why = Why::Any;
    qint64 usual = 0; // quanto dura di solito una sua partita, se si sa
};

// Quanto dura di solito una partita di ogni gioco (mediana); solo i giochi con partite di almeno un minuto.
QHash<QString, qint64> usualLength(const QList<PlaySession> &sessions);
// Cosa giocare avendo `minutes` minuti (0 = tutto il tempo che si vuole), dal consiglio migliore.
// Solo giochi pronti. `turn` cambia l'ordine fra consigli che si equivalgono.
QList<Suggestion> suggestGames(const QList<Game> &games, const QHash<QString, qint64> &usual, int minutes, qint64 now, quint32 turn);

} // namespace grafite
