#include "ui/gamemodel.h"


#include <QDateTime>
#include <QJsonArray>
#include <algorithm>

namespace grafite {

QVariant GameModel::data(const QModelIndex &index, int role) const {
    if (index.row() < 0 || index.row() >= m_games.size())
        return {};
    const Game &g = m_games[index.row()];
    switch (role) {
    case IdRole: return g.id;
    case Qt::DisplayRole:
    case TitleRole: return g.title;
    case SourceRole: return int(g.source);
    case KindRole: return int(g.kind);
    case AvailabilityRole: return int(g.availability);
    case CoverRole: return g.cover;
    case IconRole: return g.icon;
    case FavoriteRole: return g.favorite;
    case HiddenRole: return g.hidden;
    case PlaySecondsRole: return g.playSeconds;
    case LastPlayedRole: return g.lastPlayed;
    case AddedAtRole: return g.addedAt;
    case SizeRole: return g.sizeBytes;
    case RunningRole: return m_running.contains(g.id);
    case UpdatableRole: return g.updatable();
    case StatusRole: return int(g.status);
    case RatingRole: return g.rating;
    default: return {};
    }
}

QHash<int, QByteArray> GameModel::roleNames() const {
    return {{IdRole, "gameId"},           {TitleRole, "title"},       {SourceRole, "source"},
            {KindRole, "kind"},           {AvailabilityRole, "availability"}, {CoverRole, "cover"},
            {IconRole, "gameIcon"},       {FavoriteRole, "favorite"}, {HiddenRole, "isHidden"},
            {PlaySecondsRole, "playSeconds"}, {LastPlayedRole, "lastPlayed"}, {AddedAtRole, "addedAt"},
            {SizeRole, "sizeBytes"},      {RunningRole, "running"},     {UpdatableRole, "updatable"},
            {StatusRole, "status"},       {RatingRole, "rating"}};
}

int GameModel::rowOf(const QString &id) const {
    for (int i = 0; i < m_games.size(); ++i)
        if (m_games[i].id == id)
            return i;
    return -1;
}

const Game *GameModel::find(const QString &id) const {
    const int row = rowOf(id);
    return row < 0 ? nullptr : &m_games[row];
}

void GameModel::reset(QList<Game> games, QHash<QString, QList<qint64>> memberships) {
    m_memberships = std::move(memberships);
    struct Then { // a fine lavoro, comunque si esca
        GameModel *model;
        ~Then() { model->findTwins(); }
    } then{this};
    // Mantiene la posizione se la nuova scansione trova gli stessi giochi.
    bool same = games.size() == m_games.size();
    for (int i = 0; same && i < games.size(); ++i)
        same = games[i].id == m_games[i].id;
    if (same) {
        m_games = std::move(games);
        if (!m_games.isEmpty())
            emit dataChanged(index(0), index(int(m_games.size()) - 1));
        return;
    }
    beginResetModel();
    m_games = std::move(games);
    endResetModel();
}

void GameModel::update(const Game &game) {
    const int row = rowOf(game.id);
    if (row < 0) {
        beginInsertRows({}, int(m_games.size()), int(m_games.size()));
        m_games << game;
        endInsertRows();
    } else {
        m_games[row] = game;
        emit dataChanged(index(row), index(row));
    }
}

void GameModel::remove(const QString &id) {
    const int row = rowOf(id);
    if (row < 0)
        return;
    beginRemoveRows({}, row, row);
    m_games.removeAt(row);
    endRemoveRows();
}

void GameModel::findTwins() {
    m_twins.clear();
    m_spares.clear();
    for (const auto &g : m_games)
        if (!g.hidden && g.source != Source::Menu) // un programma del menu può chiamarsi come un gioco
            m_twins[searchKey(g.title).remove(u' ')] << g.id;
    for (auto it = m_twins.begin(); it != m_twins.end();) {
        if (it->size() < 2) {
            it = m_twins.erase(it);
            continue;
        }
        // Prima quello già installato, poi quello più giocato.
        std::sort(it->begin(), it->end(), [this](const QString &a, const QString &b) {
            const Game *x = find(a), *y = find(b);
            if ((x->availability == Availability::Installed) != (y->availability == Availability::Installed)) return x->availability == Availability::Installed;
            if (x->playSeconds != y->playSeconds) return x->playSeconds > y->playSeconds;
            return a < b;
        });
        for (const auto &id : it->mid(1))
            m_spares << id;
        ++it;
    }
}

QStringList GameModel::twins(const QString &id) const {
    const Game *g = find(id);
    QStringList all = g ? m_twins.value(searchKey(g->title).remove(u' ')) : QStringList();
    return all.removeAll(id) ? all : QStringList();
}

bool GameModel::isMember(const Game &game, qint64 collection) const {
    const auto rules = m_rules.constFind(collection);
    return rules != m_rules.cend() ? m_judge(game, *rules) : m_memberships.value(game.id).contains(collection);
}

void GameModel::setMemberships(QHash<QString, QList<qint64>> memberships) { m_memberships = std::move(memberships); }

void GameModel::setRunning(const QSet<QString> &ids) {
    m_running = ids;
    if (!m_games.isEmpty())
        emit dataChanged(index(0), index(int(m_games.size()) - 1), {RunningRole});
}

GameFilter::GameFilter(GameModel *model, QObject *parent) : QSortFilterProxyModel(parent), m_model(model) {
    m_collator.setNumericMode(true);
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    setSourceModel(model);
    setDynamicSortFilter(true);
    sort(0);
    connect(this, &QAbstractItemModel::modelReset, this, &GameFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &GameFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &GameFilter::countChanged);
}

bool GameFilter::matches(const Game &g, const GameModel &model, const QString &section) {
    if (section == u"hidden")
        return g.hidden;
    if (g.hidden)
        return false;
    if (section == u"favorites")
        return g.favorite;
    if (section == u"recent")
        return g.lastPlayed > 0;
    if (section == u"ready")
        return g.availability == Availability::Installed;
    if (section.startsWith(u"source:"))
        return int(g.source) == section.mid(7).toInt();
    if (section.startsWith(u"collection:"))
        return model.isMember(g, section.mid(11).toLongLong());
    return true;
}

bool GameFilter::filterAcceptsRow(int row, const QModelIndex &) const {
    const Game &g = m_model->games().at(row);
    if (!matches(g, *m_model, m_section) || !fits(g, m_facets))
        return false;
    if (m_once && !m_section.startsWith(u"source:") && m_section != u"hidden" && m_model->isSpare(g.id))
        return false;
    if (m_words.isEmpty())
        return true;
    const QString key = searchKey(g.title);
    for (const auto &w : m_words)
        if (!key.contains(w))
            return false;
    return true;
}

bool GameFilter::lessThan(const QModelIndex &a, const QModelIndex &b) const {
    const Game &x = m_model->games().at(a.row()), &y = m_model->games().at(b.row());
    const QString order = m_section == u"recent" ? QStringLiteral("played") : m_order;
    if (order == u"played" && x.lastPlayed != y.lastPlayed) return x.lastPlayed > y.lastPlayed;
    if (order == u"time" && x.playSeconds != y.playSeconds) return x.playSeconds > y.playSeconds;
    if (order == u"added" && x.addedAt != y.addedAt) return x.addedAt > y.addedAt;
    if (order == u"rating" && x.rating != y.rating) return x.rating > y.rating;
    if (order == u"size" && x.sizeBytes != y.sizeBytes) return x.sizeBytes > y.sizeBytes;
    return m_collator.compare(x.title, y.title) < 0;
}

bool GameFilter::fits(const Game &g, const QVariantMap &facets) {
    for (auto it = facets.cbegin(); it != facets.cend(); ++it) {
        const auto &value = it.value();
        bool ok = true;
        if (it.key() == u"status") ok = int(g.status) == value.toInt();
        else if (it.key() == u"rating") ok = g.rating >= value.toInt();
        else if (it.key() == u"kind") ok = int(g.kind) == value.toInt();
        else if (it.key() == u"source") ok = int(g.source) == value.toInt();
        else if (it.key() == u"genre") ok = g.info.value(QLatin1String("genres")).toArray().contains(value.toString());
        else if (it.key() == u"installed") ok = (g.availability == Availability::Installed) == value.toBool();
        else if (it.key() == u"unplayed") ok = (g.playSeconds == 0 && g.lastPlayed == 0) == value.toBool();
        if (!ok)
            return false;
    }
    return true;
}

void GameFilter::setFacets(const QVariantMap &facets) {
    if (facets == m_facets)
        return;
    m_facets = facets;
    invalidateFilter();
    emit facetsChanged();
    emit countChanged();
}

void GameFilter::setOnce(bool once) {
    if (once == m_once)
        return;
    m_once = once;
    refilter();
}

int GameFilter::rowOf(const QString &id) const {
    for (int row = 0; row < rowCount(); ++row)
        if (idAt(row) == id)
            return row;
    return -1;
}

void GameFilter::setSection(const QString &section) {
    if (section == m_section)
        return;
    m_section = section;
    invalidate();
    emit sectionChanged();
    emit countChanged();
}

void GameFilter::setSearch(const QString &search) {
    if (search == m_search)
        return;
    m_search = search;
    m_words = searchKey(search).split(u' ', Qt::SkipEmptyParts);
    invalidateFilter();
    emit searchChanged();
    emit countChanged();
}

void GameFilter::setOrder(const QString &order) {
    if (order == m_order)
        return;
    m_order = order;
    invalidate();
    emit orderChanged();
}

} // namespace grafite
