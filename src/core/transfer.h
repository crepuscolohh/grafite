#pragma once
#include "core/database.h"

#include <functional>

namespace grafite {

// Trasloco: tutta la libreria in un file solo, da riaprire su un altro computer. Qui si apre; scriverlo è di Grafite Pro.
// Dentro ci sono giochi, ore, partite, diario, profili, raccolte, copertine, temi e, volendo, le copie dei salvataggi.
// Restano fuori gli accessi ai negozi, la chiave Pro e i telefoni abbinati: sono di questo computer.
// Il file è un normale archivio .tar.gz.
namespace transfer {

struct Places {
    QString dataDir, home, savesDir;
};

struct Package { // aperto ma non ancora unito alla libreria
    QString dir;  // cartella temporanea dentro dataDir; va eliminata con discard()
    QJsonObject library;
    int games = 0, sessions = 0, entries = 0, saves = 0;
    qint64 madeAt = 0;
    QString error; // "", "format", "newer", "tar"
};

struct Merged {
    int added = 0, updated = 0;
};
using CleanRules = std::function<QJsonObject(const QJsonObject &)>;
Merged merge(Database &db, const QJsonObject &library, const Places &places, const CleanRules &cleanRules); // nel thread del database

// Lenti: fuori dal thread dell'interfaccia.
Package open(const QString &file, const Places &places);
bool adoptFiles(const Package &package, const Places &places); // copia ciò che qui manca, senza sostituire niente
void discard(const Package &package);

// Il formato, uguale per chi scrive e per chi legge.
constexpr int kVersion = 1;
bool isMoved(const QString &setting); // le altre preferenze non escono da questo computer
QJsonValue mapStrings(const QJsonValue &value, const std::function<QString(const QString &)> &f);
QString tar(const QStringList &arguments); // vuoto, o la descrizione dell'errore

} // namespace transfer
} // namespace grafite
