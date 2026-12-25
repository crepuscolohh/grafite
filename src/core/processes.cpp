#include "core/processes.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QSet>
#include <csignal>
#include <unistd.h>

namespace grafite {
namespace {

QByteArray readProc(qint64 pid, const char *name) {
    QFile f(QStringLiteral("/proc/%1/%2").arg(pid).arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QList<qint64> allPids() {
    QList<qint64> out;
    for (const auto &name : QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool ok = false;
        const qint64 pid = name.toLongLong(&ok);
        if (ok && pid != getpid())
            out << pid;
    }
    return out;
}

qint64 parentOf(qint64 pid) {
    const QByteArray stat = readProc(pid, "stat");
    const auto fields = stat.mid(stat.lastIndexOf(')') + 2).split(' '); // stato, ppid, ...
    return fields.size() > 1 ? fields[1].toLongLong() : 0;
}

} // namespace

QList<qint64> processesWithMarker(const QString &marker) {
    if (marker.isEmpty())
        return {};
    const QByteArray wanted = QByteArray(kMarkerVariable) + '=' + marker.toUtf8();
    QList<qint64> out;
    for (const qint64 pid : allPids())
        if (readProc(pid, "environ").split('\0').contains(wanted)) // vuoto per i processi zombie
            out << pid;
    return out;
}

QList<qint64> processesOfSteamGame(const QString &appId) {
    const auto pids = allPids();
    const QByteArray wanted = "AppId=" + appId.toUtf8();
    QSet<qint64> family;
    for (const qint64 pid : pids) {
        const auto words = readProc(pid, "cmdline").split('\0');
        if (words.contains("SteamLaunch") && words.contains(wanted))
            family << pid;
    }
    if (family.isEmpty())
        return {};
    QHash<qint64, qint64> parents;
    for (const qint64 pid : pids)
        parents.insert(pid, parentOf(pid));
    for (bool grew = true; grew;) {
        grew = false;
        for (auto it = parents.cbegin(); it != parents.cend(); ++it)
            if (!family.contains(it.key()) && family.contains(it.value())) {
                family << it.key();
                grew = true;
            }
    }
    return family.values();
}

void signalProcesses(const QList<qint64> &pids, int signal) {
    for (const qint64 pid : pids)
        if (pid > 1)
            ::kill(static_cast<pid_t>(pid), signal);
}

} // namespace grafite
