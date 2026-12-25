#include "core/suggest.h"

#include <QHashFunctions>
#include <algorithm>

namespace grafite {

QHash<QString, qint64> usualLength(const QList<PlaySession> &sessions) {
    QHash<QString, QList<qint64>> lengths;
    for (const auto &s : sessions)
        if (s.lastSeen - s.startedAt >= 60)
            lengths[s.gameId] << s.lastSeen - s.startedAt;
    QHash<QString, qint64> out;
    for (auto it = lengths.begin(); it != lengths.end(); ++it) {
        auto &l = it.value();
        std::nth_element(l.begin(), l.begin() + l.size() / 2, l.end());
        out.insert(it.key(), l[l.size() / 2]);
    }
    return out;
}

QList<Suggestion> suggestGames(const QList<Game> &games, const QHash<QString, qint64> &usual, int minutes, qint64 now, quint32 turn) {
    using Why = Suggestion::Why;
    struct Scored {
        Suggestion s;
        double points;
    };
    QList<Scored> all;
    for (const auto &g : games) {
        if (g.hidden || g.availability != Availability::Installed)
            continue;
        const qint64 length = usual.value(g.id), have = qint64(minutes) * 60;
        const double days = g.lastPlayed ? double(now - g.lastPlayed) / 86400 : -1;
        // Chi di solito ci passa più tempo di quello che ha adesso smetterebbe sul più bello.
        if (have && length > have * 5 / 4)
            continue;
        Scored c{{g.id, Why::Any, length}, 0};
        if (g.lastPlayed && days < 14 && g.playSeconds > 1800) {
            c.s.why = Why::KeepGoing;
            c.points = 3;
        } else if (!g.lastPlayed && !g.playSeconds) {
            c.s.why = Why::NeverPlayed;
            c.points = have && have < 45 * 60 ? 1 : 2.6; // la prima volta serve tempo
        } else if (days >= 60 && g.playSeconds > 3600) {
            c.s.why = Why::Forgotten;
            c.points = 2.4;
        } else {
            c.points = 1.2;
        }
        if (have && length && length >= have / 2) {
            c.s.why = Why::Fits;
            c.points += 1.5;
        }
        c.points += g.favorite ? 0.8 : 0;
        c.points += double(qHash(g.id, turn) % 1000) / 500; // un po' di sorpresa, diversa a ogni turno
        all << c;
    }
    std::sort(all.begin(), all.end(), [](const Scored &a, const Scored &b) { return a.points != b.points ? a.points > b.points : a.s.gameId < b.s.gameId; });
    QList<Suggestion> out;
    for (const auto &c : all)
        out << c.s;
    return out;
}

} // namespace grafite
