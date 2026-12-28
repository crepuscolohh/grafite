#include "core/game.h"

#include "core/textkey.h"

namespace grafite {

QString searchKey(const QString &text) {
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD))
        if (c.category() != QChar::Mark_NonSpacing)
            out += c.toLower();
    return out;
}

QJsonObject launchSettings(const Game &g) {
    return {{QStringLiteral("arguments"), g.arguments}, {QStringLiteral("launchOptions"), g.launchOptions}, {QStringLiteral("environment"), g.environment},
            {QStringLiteral("runner"), g.runner}, {QStringLiteral("gamemode"), g.gamemode}, {QStringLiteral("mangohud"), g.mangohud},
            {QStringLiteral("gamescope"), g.gamescope}, {QStringLiteral("gamescopeArgs"), g.gamescopeArgs},
            {QStringLiteral("gpu"), g.gpu}, {QStringLiteral("fpsLimit"), g.fpsLimit}, {QStringLiteral("beforeRun"), g.beforeRun}, {QStringLiteral("afterRun"), g.afterRun}};
}

Game withProfile(Game g, const Profile &p) {
    const auto &d = p.data;
    g.arguments = d.value(QLatin1String("arguments")).toString(g.arguments);
    g.launchOptions = d.value(QLatin1String("launchOptions")).toString(g.launchOptions);
    g.environment = d.value(QLatin1String("environment")).toString(g.environment);
    g.runner = d.value(QLatin1String("runner")).toString(g.runner);
    g.gamemode = d.value(QLatin1String("gamemode")).toBool(g.gamemode);
    g.mangohud = d.value(QLatin1String("mangohud")).toBool(g.mangohud);
    g.gamescope = d.value(QLatin1String("gamescope")).toBool(g.gamescope);
    g.gamescopeArgs = d.value(QLatin1String("gamescopeArgs")).toString(g.gamescopeArgs);
    g.gpu = d.value(QLatin1String("gpu")).toString(g.gpu);
    g.fpsLimit = d.value(QLatin1String("fpsLimit")).toInt(g.fpsLimit);
    g.beforeRun = d.value(QLatin1String("beforeRun")).toString(g.beforeRun);
    g.afterRun = d.value(QLatin1String("afterRun")).toString(g.afterRun);
    return g;
}

} // namespace grafite
