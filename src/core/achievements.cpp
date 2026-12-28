#include "core/achievements.h"

#include "core/catalogue.h"
#include "core/vdf.h"

#include <QDir>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

// Un testo dello schema: o è uno solo, o ce n'è uno per lingua.
QString localized(const VdfNode *node, const QString &language) {
    if (!node)
        return {};
    if (!node->isObject)
        return node->value;
    const QString mine = node->text(language);
    return mine.isEmpty() ? node->text(u"english") : mine;
}

} // namespace

QList<Achievement> steamAchievements(const QString &root, const QString &appId, const QString &code) {
    const QDir dir(root + u"/appcache/stats"_s);
    const auto schema = parseBinaryVdfFile(dir.filePath(u"UserGameStatsSchema_%1.bin"_s.arg(appId)));
    if (!schema || schema->children.empty())
        return {};
    // Con più persone sullo stesso Steam vale il file più recente: è di chi ha giocato per ultimo.
    const auto mine = dir.entryInfoList({u"UserGameStats_*_%1.bin"_s.arg(appId)}, QDir::Files, QDir::Time);
    const auto stats = mine.isEmpty() ? std::nullopt : parseBinaryVdfFile(mine.first().filePath());
    const VdfNode *cache = stats ? stats->child(u"cache") : nullptr;
    const VdfNode *groups = schema->children.front().child(u"stats");
    if (!groups)
        return {};
    const QString language = steamLanguage(code);
    QList<Achievement> out;
    for (const auto &group : groups->children) {
        const VdfNode *bits = group.child(u"bits");
        if (!bits)
            continue; // una statistica, non un gruppo di obiettivi
        const VdfNode *got = cache ? cache->child(group.key) : nullptr;
        const quint32 data = got ? quint32(got->text(u"data").toLongLong()) : 0;
        const VdfNode *times = got ? got->child(u"AchievementTimes") : nullptr;
        for (const auto &bit : bits->children) {
            const VdfNode *display = bit.child(u"display");
            if (!display)
                continue;
            Achievement a{localized(display->child(u"name"), language), localized(display->child(u"desc"), language), 0, display->text(u"hidden") == u"1"};
            const uint index = bit.key.toUInt();
            if (index < 32 && (data >> index) & 1)
                a.when = qMax<qint64>(1, times ? times->text(bit.key).toLongLong() : 0);
            if (!a.name.isEmpty())
                out << a;
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Achievement &a, const Achievement &b) { return a.when > b.when; });
    return out;
}

} // namespace grafite
