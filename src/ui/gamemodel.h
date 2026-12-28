#pragma once
#include "core/game.h"
#include "core/textkey.h"

#include <QAbstractListModel>
#include <QCollator>
#include <QHash>
#include <QVariantMap>
#include <QSet>
#include <QSortFilterProxyModel>
#include <functional>

namespace grafite {

class GameModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1, TitleRole, SourceRole, KindRole, AvailabilityRole, CoverRole, IconRole, FavoriteRole,
        HiddenRole, PlaySecondsRole, LastPlayedRole, AddedAtRole, SizeRole, RunningRole, UpdatableRole, StatusRole, RatingRole
    };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_games.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reset(QList<Game> games, QHash<QString, QList<qint64>> memberships);
    void update(const Game &game);
    void remove(const QString &id);
    void setMemberships(QHash<QString, QList<qint64>> memberships);
    // Le raccolte con delle regole: chi ne fa parte lo dice `judge`.
    using Judge = std::function<bool(const Game &, const QJsonObject &rules)>;
    void setRules(QHash<qint64, QJsonObject> rules) { m_rules = std::move(rules); }
    void setJudge(Judge judge) { m_judge = std::move(judge); }
    void setRunning(const QSet<QString> &ids);

    const QList<Game> &games() const { return m_games; }
    const Game *find(const QString &id) const;
    bool isMember(const Game &game, qint64 collection) const;
    // Lo stesso gioco posseduto in più negozi.
    QStringList twins(const QString &id) const; // gli altri, senza quelli nascosti
    bool isSpare(const QString &id) const { return m_spares.contains(id); } // ce n'è una copia che viene prima
    void findTwins();

private:
    int rowOf(const QString &id) const;
    QList<Game> m_games;
    QHash<QString, QList<qint64>> m_memberships;
    QHash<qint64, QJsonObject> m_rules;
    Judge m_judge = [](const Game &, const QJsonObject &) { return false; };
    QSet<QString> m_running, m_spares;
    QHash<QString, QStringList> m_twins; // titolo senza spazi → i suoi id
};

class GameFilter : public QSortFilterProxyModel {
    Q_OBJECT
    // "all", "favorites", "recent", "ready", "hidden", "source:<n>" o "collection:<id>"
    Q_PROPERTY(QString section READ section WRITE setSection NOTIFY sectionChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY orderChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Condizioni che si sommano alla sezione: status, rating (almeno), kind, source, genre, installed, unplayed.
    Q_PROPERTY(QVariantMap facets READ facets WRITE setFacets NOTIFY facetsChanged)
public:
    explicit GameFilter(GameModel *model, QObject *parent = nullptr);

    QString section() const { return m_section; }
    QString search() const { return m_search; }
    QString order() const { return m_order; }
    int count() const { return rowCount(); }
    void setSection(const QString &section);
    void setSearch(const QString &search);
    void setOrder(const QString &order);
    QVariantMap facets() const { return m_facets; }
    void setFacets(const QVariantMap &facets);
    void setOnce(bool once); // un gioco posseduto più volte si vede una volta sola
    bool once() const { return m_once; }
    static bool fits(const Game &game, const QVariantMap &facets);
    void refilter() { invalidateFilter(); emit countChanged(); }
    static bool matches(const Game &game, const GameModel &model, const QString &section);

    Q_INVOKABLE QString idAt(int row) const { return index(row, 0).data(GameModel::IdRole).toString(); }
    Q_INVOKABLE int rowOf(const QString &id) const;

signals:
    void sectionChanged();
    void searchChanged();
    void orderChanged();
    void countChanged();
    void facetsChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &a, const QModelIndex &b) const override;

private:
    GameModel *m_model;
    QCollator m_collator;
    QString m_section = QStringLiteral("all"), m_search, m_order = QStringLiteral("title");
    QStringList m_words;
    QVariantMap m_facets;
    bool m_once = false;
};

} // namespace grafite
