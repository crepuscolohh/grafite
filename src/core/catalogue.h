#pragma once
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrl>

// Ciò che si può sapere di un gioco da fonti pubbliche. Qui si leggono le risposte; la rete è in core/fetcher.h.
namespace grafite {

// La lingua come la chiama Steam: "it" → "italian".
QString steamLanguage(const QString &code);

QUrl detailsUrl(const QString &appId, const QString &language);
// appId, about, developers, publishers, genres (id di Steam), released, score, controller, language. Vuoto se non c'è.
QJsonObject parseDetails(const QByteArray &json, const QString &appId, const QString &language);
QString genreName(const QString &id); // nella lingua dell'interfaccia; vuoto se non è un genere di gioco

QUrl protonDbUrl(const QString &appId);
QString parseProtonDb(const QByteArray &json); // "platinum", "gold", "silver", "bronze", "borked"; vuoto se non si sa
QString protonDbName(const QString &tier);

struct NewsItem {
    QString title;
    QUrl url;
    qint64 date = 0;
};
QUrl newsUrl(const QString &appId);
QList<NewsItem> parseNews(const QByteArray &json);

struct FreeGame {
    QString id, title;
    QUrl image, page;
    qint64 from = 0, until = 0;
    bool now = false;
};
QUrl freeGamesUrl(const QString &country);
// Prima quelli già gratis, poi quelli in arrivo.
QList<FreeGame> parseFreeGames(const QByteArray &json, qint64 now);

struct Release {
    QString version;
    QUrl page;
};
QUrl latestReleaseUrl();
Release parseRelease(const QByteArray &json);
bool isNewer(const QString &version, const QString &than);

// Una versione di Proton da scaricare.
struct RunnerRelease {
    QString name;
    QUrl url;
    qint64 bytes = 0;
    QByteArray sha256; // in esadecimale; se manca c'è `sums`
    QUrl sums;         // un file con lo SHA-512
    QString date;
};
QUrl runnerReleasesUrl();
QList<RunnerRelease> parseRunnerReleases(const QByteArray &json, const QString &cpu);

} // namespace grafite
