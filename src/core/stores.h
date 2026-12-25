#pragma once
#include "core/game.h"

#include <QHash>
#include <QUrl>
#include <optional>

// Epic, GOG e Amazon non hanno un programma per Linux. Grafite comanda tre programmi liberi già
// collaudati (legendary, gogdl, nile); qui c'è tutto ciò che si può ricavare senza avviarli.
namespace grafite {

struct StoreInfo {
    Source source;
    QString key;  // "epic": inizio degli id e nome della cartella
    QString name; // "Epic Games"
};
const StoreInfo &storeInfo(Source source);
QString storeGameId(Source source, const QString &sourceId);

// Il programma che parla con il negozio, a una versione precisa e con l'impronta che deve avere.
struct StoreTool {
    QString name;
    QString version;
    QString project; // pagina del progetto
    QUrl url;
    QByteArray sha256;
    qint64 bytes = 0;
    bool python = false;
};
// Vuoto se il programma non esiste per questo processore.
std::optional<StoreTool> storeTool(Source source, const QString &cpu);

// Il codice di accesso dentro ciò che la persona ha copiato: un indirizzo, una pagina o il codice stesso.
// Con strict = true accetta solo testi inequivocabili: serve per riconoscerli da soli negli appunti.
QString signInCode(Source source, const QString &text, bool strict);

// Giochi posseduti, come li elenca ogni negozio. In Game::store finiscono:
//   cover, hero (indirizzi), platforms, blocked (l'altro programma che il gioco pretende), dlcs (nomi),
//   args, cwd (come avviarlo), language, withDlcs (scelti all'installazione, per gli aggiornamenti).
QList<Game> parseEpicLibrary(const QByteArray &json);
QList<Game> parseAmazonLibrary(const QByteArray &json);
struct GogPage {
    QList<Game> games;
    int pages = 0; // 0 = risposta non valida
};
GogPage parseGogPage(const QByteArray &json);
std::pair<QString, QString> parseGogArt(const QByteArray &json); // copertina e banner
QString parseGogBuild(const QByteArray &json);                   // ultima versione per Windows
QString parseGogLinuxVersion(const QByteArray &json);

struct InstalledGame {
    QString sourceId, title, path, version;
    QString program, arguments, workingDir;
    bool native = false;
    bool present = false; // la cartella c'è davvero
    qint64 bytes = 0;
};
// I giochi installati secondo i registri dei tre programmi (e di Grafite per GOG). Legge anche i dischi
// dei giochi: chi ha un disco esterno può aspettare qualche secondo.
QHash<QString, InstalledGame> readInstalled(Source source, const QString &storesDir);
// I file che un gioco Amazon dovrebbe avere, con le dimensioni. Vuoto se l'elenco non si riesce a leggere.
QHash<QString, qint64> parseAmazonManifest(const QByteArray &data);
// nile dichiara installato un gioco anche se un file non è arrivato: qui si controlla. Vero se c'è tutto.
bool amazonFilesComplete(const InstalledGame &game, const QString &storesDir);
void applyInstalled(Game &game, const QHash<QString, InstalledGame> &installed);
// GOG non ha un registro suo: lo tiene Grafite.
bool writeGogInstalled(const QString &storesDir, const InstalledGame &game);
bool dropGogInstalled(const QString &storesDir, const QString &sourceId);

// Il nome con cui si è entrati, o una stringa vuota.
QString accountName(Source source, const QString &storesDir);
bool isSignedIn(Source source, const QString &storesDir);

struct Progress {
    double percent = -1;
    double bytesPerSecond = -1;
    int secondsLeft = -1;
};
// Aggiorna `progress` con una riga dei programmi; false se la riga parla d'altro.
bool readProgress(const QString &line, Progress &progress);

struct Licence {
    QString title, url;
};
// Ciò che serve sapere prima di installare.
struct InstallPlan {
    qint64 downloadBytes = 0;
    qint64 diskBytes = 0;
    qint64 dlcDownloadBytes = 0, dlcDiskBytes = 0; // da aggiungere se si vogliono anche i DLC
    QString version;
    QStringList languages;
    QString language; // quella scelta, tra le disponibili
    QStringList dlcs;
    QList<Licence> licences; // ancora da accettare
    QString error;
};
InstallPlan parsePlan(Source source, const QByteArray &json, const QString &language);

QList<Licence> parseLicences(const QByteArray &json);
// La lingua disponibile più vicina a quella voluta: "it" va bene per "it-IT", altrimenti inglese.
QString closestLanguage(const QStringList &available, const QString &wanted);

// Aggiunge ai comandi scelti dall'utente quelli che chiede il gioco.
Game withStoreArguments(Game game);
// Legge la risposta di `legendary launch --json` o di `nile launch --json`. Vuoto se non è valida.
std::optional<Game> withLaunchReply(Source source, Game game, const QByteArray &json);

// Le cartelle create da Grafite hanno un segno. Solo quelle si possono cancellare.
QString folderName(const QString &title, const QString &fallback);
QString freeFolder(const QString &base, const QString &title, const QString &gameId);
bool markFolder(const QString &path, const QString &gameId);
bool ownsFolder(const QString &path, const QString &gameId);
bool removeOwnedFolder(const QString &path, const QString &gameId, const QString &home);
// Toglie il segno e, se non è rimasto altro, la cartella. Vero se la cartella non c'è più.
bool releaseFolder(const QString &path, const QString &gameId);

// Un percorso di Windows dentro una cartella vera, senza badare alle maiuscole.
QString resolveWindowsPath(const QString &base, const QString &relative);

} // namespace grafite
