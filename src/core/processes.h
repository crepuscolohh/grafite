#pragma once
#include <QList>
#include <QString>

namespace grafite {

inline constexpr char kMarkerVariable[] = "GRAFITE_SESSION";

// Tutti i processi dell'utente nati, anche indirettamente, con quel marcatore nell'ambiente.
QList<qint64> processesWithMarker(const QString &marker);
// I processi di un gioco Steam in corso, trovati tramite il programma con cui Steam lo avvolge.
QList<qint64> processesOfSteamGame(const QString &appId);
void signalProcesses(const QList<qint64> &pids, int signal);

} // namespace grafite
