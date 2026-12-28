#pragma once
#include "core/steam.h"

namespace grafite {

struct Achievement {
    QString name, about;
    qint64 when = 0; // 0 = non ancora ottenuto
    bool hidden = false;
};
// Gli obiettivi di un gioco di Steam, dai file che Steam tiene su questo computer: niente rete, niente account.
// Prima quelli ottenuti, dal più recente. Vuoto se Steam non li ha ancora scaricati.
QList<Achievement> steamAchievements(const QString &root, const QString &appId, const QString &language);

} // namespace grafite
