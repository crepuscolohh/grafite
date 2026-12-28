#pragma once
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace grafite {

enum class Source { Steam = 0, Menu = 1, Manual = 2, Epic = 3, Gog = 4, Amazon = 5 };
// I negozi che Grafite gestisce da sé: accesso, download, aggiornamenti.
inline constexpr Source kStores[] = {Source::Epic, Source::Gog, Source::Amazon};
inline bool isStore(Source s) { return s >= Source::Epic; }
enum class Kind { Native = 0, Windows = 1, Steam = 2, Rom = 3 };
enum class Availability {
    Installed = 0,
    Unavailable = 1, // disco scollegato o file spostati
    NotInstalled = 2
};

// A che punto è la persona con un gioco: lo decide lei.
enum class Status { None = 0, Backlog = 1, Playing = 2, Finished = 3, Dropped = 4 };

struct Game {
    QString id;       // stabile, per esempio "steam:730" o "manual:<uuid>"
    Source source = Source::Manual;
    QString sourceId; // l'id usato dalla sorgente: app id, id del file .desktop
    Kind kind = Kind::Native;

    QString title;
    bool titleEdited = false;

    QString program;
    QString arguments; // sintassi della shell
    QString workingDir;
    QString installDir;
    qint64 sizeBytes = 0;
    Availability availability = Availability::Installed;

    // Impostazioni di avvio scelte dall'utente
    QString runner;     // Runner::id o Emulator::id; vuoto = predefinito
    QString prefix;     // vuoto = un prefix per ogni gioco
    QString environment; // un NOME=valore per riga
    QString launchOptions; // sintassi di Steam con %command%
    bool gamemode = false;
    bool mangohud = false;
    bool gamescope = false;
    QString gamescopeArgs;
    bool terminal = false;
    QString gpu;        // Gpu::id; vuoto = decide il sistema
    int fpsLimit = 0;   // 0 = nessun limite
    QString beforeRun;  // comandi della shell attorno alla partita
    QString afterRun;

    QString cover;
    QString hero;
    QString icon;
    bool artEdited = false;

    bool favorite = false;
    bool hidden = false;
    QString notes;
    Status status = Status::None;
    qint64 statusAt = 0; // da quando
    int rating = 0;      // da 1 a 5; 0 = nessun voto
    QJsonObject info;    // dal catalogo di Steam: vedi core/catalogue.h
    qint64 addedAt = 0;    // secondi unix
    qint64 lastPlayed = 0; // secondi unix
    qint64 playSeconds = 0;

    // Solo per i giochi dei negozi
    QString version;   // installata; vuota se il gioco non è installato
    QString latest;    // l'ultima pubblicata, se si conosce
    QJsonObject store; // dati del negozio: vedi core/stores.h

    bool updatable() const {
        return availability == Availability::Installed && !version.isEmpty() && !latest.isEmpty() && version != latest;
    }
};

struct Collection {
    qint64 id = 0;
    QString name;
    int count = 0;
    QJsonObject rules; // vuoto = giochi scelti a mano; altrimenti vedi core/rules.h
};

// Un altro modo di avviare lo stesso gioco: sostituisce le impostazioni di avvio che contiene.
struct Profile {
    qint64 id = 0;
    QString gameId;
    QString name;
    QJsonObject data;
};
Game withProfile(Game game, const Profile &profile);
QJsonObject launchSettings(const Game &game); // quelle che un profilo può cambiare

struct DiaryEntry {
    qint64 id = 0;
    QString gameId;
    qint64 writtenAt = 0;
    QString text;
};

// Una schermata fatta durante una partita. L'immagine resta dov'è: qui c'è solo il collegamento.
struct Shot {
    QString path;
    QString gameId;
    qint64 takenAt = 0;
};

struct PlaySession {
    qint64 id = 0;
    QString gameId;
    QString marker;
    qint64 startedAt = 0;
    qint64 lastSeen = 0;
    bool open = false;
};

} // namespace grafite
