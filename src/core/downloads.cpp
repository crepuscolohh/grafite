#include "core/downloads.h"

#include "core/background.h"
#include "core/processes.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <csignal>

using namespace Qt::StringLiterals;

namespace grafite {

Downloads::Downloads(StoreClient &client, QString logDir, QString home, QObject *parent)
    : QObject(parent), m_client(client), m_logDir(std::move(logDir)), m_home(std::move(home)) {
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, &Downloads::kill);
}

Downloads::~Downloads() { shutdown(); }

const Downloads::Job *Downloads::find(const QString &gameId) const {
    for (const auto &j : m_jobs)
        if (j.gameId == gameId)
            return &j;
    return nullptr;
}

Downloads::Job *Downloads::job(const QString &gameId) { return const_cast<Job *>(find(gameId)); }

// ---------------------------------------------------------------- richieste

bool Downloads::add(Job j) {
    if (find(j.gameId) || m_uninstalls.contains(j.gameId))
        return false;
    j.state = State::Queued;
    m_jobs << j;
    save();
    emit changed();
    pump();
    return true;
}

void Downloads::pause(const QString &gameId) {
    Job *j = job(gameId);
    if (!j)
        return;
    if (j->state == State::Queued) {
        j->state = State::Paused;
        save();
        emit changed();
    } else if (j->state == State::Running) {
        interrupt(Wish::Pause);
    }
}

void Downloads::pauseStore(Source source) {
    for (const auto &j : QList<Job>(m_jobs))
        if (j.source == source)
            pause(j.gameId);
}

void Downloads::resume(const QString &gameId) {
    Job *j = job(gameId);
    if (!j || (j->state != State::Paused && j->state != State::Failed))
        return;
    j->state = State::Queued;
    j->error.clear();
    save();
    emit changed();
    pump();
}

void Downloads::setHeld(bool held) {
    if (held == m_held)
        return;
    m_held = held;
    if (held)
        interrupt(Wish::Yield);
    emit changed();
    pump();
}

void Downloads::cancel(const QString &gameId) {
    const Job *j = find(gameId);
    if (!j || m_removing.contains(gameId))
        return;
    if (m_current == gameId) {
        if (!m_verifying) // a lavoro finito non c'è più niente da annullare
            interrupt(Wish::Cancel);
        return;
    }
    discard(*j);
}

void Downloads::uninstall(const Game &game) {
    if (m_uninstalls.contains(game.id) || find(game.id))
        return;
    m_uninstalls.insert(game.id, game);
    emit changed();
    // legendary e nile non sopportano due lavori insieme: il download in corso lascia il posto e poi riprende.
    if (const Job *j = find(m_current); j && j->source == game.source && game.source != Source::Gog)
        interrupt(Wish::Yield);
    pump();
}

// ---------------------------------------------------------------- lavoro

void Downloads::pump() {
    if (m_quitting)
        return;
    QSet<Source> busy;
    for (const auto &id : std::as_const(m_removing))
        if (m_uninstalls.contains(id))
            busy << m_uninstalls[id].source;
    if (const Job *j = find(m_current))
        busy << j->source;
    for (const auto &game : QHash<QString, Game>(m_uninstalls)) {
        if (m_removing.contains(game.id) || (game.source != Source::Gog && busy.contains(game.source)))
            continue;
        m_removing << game.id;
        busy << game.source;
        removeGame(game);
    }
    if (!m_current.isEmpty() || m_held)
        return;
    for (auto &j : m_jobs) {
        const bool waits = j.source != Source::Gog &&
                           std::any_of(m_uninstalls.cbegin(), m_uninstalls.cend(), [&](const Game &g) { return g.source == j.source; });
        if (j.state == State::Queued && !waits && !m_removing.contains(j.gameId) && !(m_inUse && m_inUse(j.gameId)))
            return start(j);
    }
}

void Downloads::command(const Job &j, QStringList &a) {
    const Action action = j.rechecking ? Action::Repair : j.action;
    const QFileInfo folder(j.path);
    switch (j.source) {
    case Source::Epic:
        if (action == Action::Repair) {
            a = {u"-y"_s, u"repair"_s, j.sourceId};
        } else {
            // Anche per aggiornare si usa "install": "update" si interrompe se c'è un DLC non installato.
            a = {u"-y"_s, u"install"_s, j.sourceId, u"--skip-sdl"_s, j.dlcs ? u"--with-dlcs"_s : u"--skip-dlcs"_s};
            if (action == Action::Install)
                a << u"--base-path"_s << folder.path() << u"--game-folder"_s << folder.fileName();
        }
        break;
    case Source::Gog:
        // "update" e "repair" prendono la cartella esatta; "download" ne sceglierebbe una da sé.
        a = {action == Action::Repair ? u"repair"_s : u"update"_s, j.sourceId, u"--path"_s, j.path,
             u"--platform"_s, j.native ? u"linux"_s : u"windows"_s, j.dlcs ? u"--with-dlcs"_s : u"--skip-dlcs"_s,
             u"--lang"_s, j.language.isEmpty() ? u"en-US"_s : j.language};
        break;
    default:
        a = {action == Action::Install ? u"install"_s : action == Action::Update ? u"update"_s : u"verify"_s, j.sourceId, u"--path"_s, j.path};
    }
}

void Downloads::start(Job &j) {
    m_current = j.gameId;
    m_wish = Wish::None;
    m_partial.clear();
    m_lastError.clear();
    m_allDone = m_damaged = m_verifying = false;
    m_startedAt = QDateTime::currentSecsSinceEpoch();

    const QString base = QFileInfo(j.path).path();
    const QString id = j.gameId;
    if (!QFileInfo(j.action == Action::Install ? base : j.path).isDir()) // un disco scollegato non va ricreato altrove
        return conclude(id, tr("The folder is not there. Is its disk connected?") + u'\n' + (j.action == Action::Install ? base : j.path));
    if (j.action == Action::Install && !markFolder(j.path, id))
        return conclude(id, tr("Grafite cannot write in this folder:") + u'\n' + base);

    // Un registro rimasto da un'installazione cancellata a mano farebbe credere a gogdl che i file ci siano già.
    if (j.source == Source::Gog && j.action == Action::Install && !j.started)
        QFile::remove(m_client.dir() + u"/gog/heroic_gogdl/manifests/"_s + j.sourceId);

    j.state = State::Running;
    j.started = true;
    j.error.clear();
    j.progress.bytesPerSecond = j.progress.secondsLeft = -1;
    j.marker = QUuid::createUuid().toString(QUuid::WithoutBraces);
    save();

    QStringList arguments;
    command(j, arguments);
    QDir().mkpath(m_logDir);
    static const QRegularExpression unsafe(u"[^A-Za-z0-9._-]"_s);
    m_log.setFileName(m_logDir + u'/' + logId(id).replace(unsafe, u"_"_s) + u".log"_s);
    if (m_log.open(QIODevice::WriteOnly | QIODevice::Truncate))
        m_log.setPermissions(QFile::ReadOwner | QFile::WriteOwner);

    m_process = m_client.process(j.source, arguments, this);
    auto env = m_process->processEnvironment();
    env.insert(QLatin1StringView(kMarkerVariable), j.marker);
    m_process->setProcessEnvironment(env);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        m_partial += m_process->readAllStandardOutput();
        // Le righe di avanzamento possono finire anche con un ritorno a capo semplice.
        for (qsizetype end; (end = m_partial.indexOf('\n')) >= 0; m_partial.remove(0, end + 1))
            read(QString::fromUtf8(m_partial.first(end)).trimmed());
    });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus s) { ended(s == QProcess::NormalExit ? code : -1, true); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            ended(-1, false);
    });
    m_process->start();
    emit changed();
}

void Downloads::read(const QString &line) {
    Job *j = job(m_current);
    if (!j || line.isEmpty())
        return;
    if (readProgress(line, j->progress)) {
        emit progressed(m_current);
        return;
    }
    // Dal registro si toglie l'avanzamento (una riga al secondo) e ciò che somiglia a una credenziale.
    if (m_log.isOpen() && m_log.size() < 2 * 1024 * 1024)
        m_log.write(StoreClient::withoutSecrets(line).toUtf8() + '\n');
    if (line.contains(u"All done! Download manager quitting"_s) || line.contains(u"Download size is 0"_s) ||
        line.contains(u"Nothing to do"_s) || line.contains(u"All files look good"_s) || line.contains(u"Game is up to date"_s))
        m_allDone = true;
    if (line.startsWith(u"Checksum error"_s))
        m_damaged = true;
    static const QRegularExpression problem(uR"re((?:! Failure:|\b(?:ERROR|CRITICAL|FATAL)(?:\s*\[\w+\])?:)\s*(.+)$)re"_s);
    if (const auto m = problem.match(line); m.hasMatch() && !line.contains(u"Installation cannot proceed"_s))
        m_lastError = StoreClient::withoutSecrets(m.captured(1)).left(300);
}

void Downloads::interrupt(Wish wish) {
    Job *j = job(m_current);
    if (!j || !m_process || m_verifying)
        return;
    // Annullare vince sul mettere in pausa, mai il contrario.
    if (m_wish != Wish::Cancel)
        m_wish = wish;
    if (j->state == State::Stopping)
        return;
    j->state = State::Stopping;
    emit changed();
    const qint64 main = m_process->processId();
    if (j->source == Source::Gog) {
        signalProcesses({main}, SIGTERM); // pensa lui ai suoi aiutanti e salva il punto di ripresa
    } else {
        // Il principale per primo: se vedesse morire il download prima di sapere perché, segnerebbe il gioco come installato.
        const int signal = j->source == Source::Epic ? SIGINT : SIGTERM;
        auto pids = processesWithMarker(j->marker);
        pids.removeAll(main);
        signalProcesses({main}, signal);
        signalProcesses(pids, signal);
    }
    m_patience.start(20000);
}

void Downloads::kill() {
    const Job *j = find(m_current);
    if (!j || !m_process)
        return;
    signalProcesses({m_process->processId()}, SIGKILL);
    signalProcesses(processesWithMarker(j->marker), SIGKILL);
}

void Downloads::ended(int code, bool started) {
    m_patience.stop();
    if (started) {
        m_partial += m_process->readAllStandardOutput() + '\n';
        for (const auto &line : m_partial.split('\n'))
            read(QString::fromUtf8(line).trimmed());
    } else {
        m_lastError = tr("%1 could not be started: %2").arg(m_process->program(), m_process->errorString());
    }
    m_process->deleteLater();
    m_process = nullptr;
    m_log.close();
    Job *j = job(m_current);
    if (!j)
        return;
    const QString id = m_current;
    if (m_quitting || m_wish != Wish::None) {
        // Gli aiutanti rimasti scriverebbero ancora nella cartella.
        signalProcesses(processesWithMarker(j->marker), SIGKILL);
        const Wish wish = std::exchange(m_wish, Wish::None);
        j->state = wish == Wish::Pause ? State::Paused : State::Queued;
        m_current.clear();
        if (wish == Wish::Cancel)
            discard(*j); // anche se nel frattempo si sta chiudendo
        save();
        emit changed();
        pump();
        return;
    }
    if (!started)
        return conclude(id, m_lastError);
    m_verifying = true;
    verify(*j, code);
}

// I tre programmi escono con 0 anche quando non hanno finito. Qui si guarda cosa c'è davvero sul disco.
void Downloads::verify(const Job &j, int code) {
    struct Outcome {
        bool registered = false, complete = false;
    };
    inBackground(this, [j, dir = m_client.dir(), since = m_startedAt, allDone = m_allDone, code] {
        Outcome o;
        if (j.source == Source::Gog) {
            const QFileInfo record(j.native ? j.path + u"/.gogdl-linux-manifest"_s : dir + u"/gog/heroic_gogdl/manifests/"_s + j.sourceId);
            // Il registro viene scritto solo alla fine: se è più vecchio dell'inizio, il lavoro non è arrivato in fondo.
            o.registered = record.exists();
            o.complete = code == 0 && o.registered && (allDone || record.lastModified().toSecsSinceEpoch() >= since - 2);
            return o;
        }
        const auto installed = readInstalled(j.source, dir).value(j.sourceId);
        o.registered = installed.present;
        o.complete = o.registered && code == 0;
        if (j.source == Source::Epic)
            o.complete = o.complete && allDone; // vedi interrupt()
        else
            o.complete = o.complete && amazonFilesComplete(installed, dir);
        return o;
    }, [this, id = j.gameId, code](const Outcome &o) {
        Job *j = job(id);
        if (!j || m_current != id)
            return;
        if (j->source == Source::Amazon && o.registered && (m_damaged || !o.complete) && !j->rechecking) {
            j->rechecking = true; // un secondo passaggio scarica solo ciò che manca o è rovinato
            return start(*j);
        }
        if (o.complete && !m_damaged)
            return conclude(id, {});
        if ((code == 2 && j->source == Source::Gog) || m_lastError.contains(u"disk space"_s) || m_lastError.contains(u"space available"_s))
            m_lastError = tr("There is not enough space on the disk.");
        conclude(id, m_lastError.isEmpty() ? tr("The download stopped before the end. Try again: it continues from where it was.") : m_lastError);
    });
}

void Downloads::conclude(const QString &gameId, const QString &error) {
    m_current.clear();
    m_verifying = false;
    Job *j = job(gameId);
    if (!j)
        return;
    j->rechecking = false;
    if (error.isEmpty()) {
        const Job done = *j;
        if (done.source == Source::Gog) {
            InstalledGame g = readInstalled(Source::Gog, m_client.dir()).value(done.sourceId);
            g.sourceId = done.sourceId;
            g.title = done.title;
            g.path = done.path;
            g.native = done.native;
            if (!done.version.isEmpty()) g.version = done.version;
            if (done.bytes) g.bytes = done.bytes;
            if (!writeGogInstalled(m_client.dir(), g)) {
                j->state = State::Failed;
                j->error = tr("The disk with Grafite's data is full or read-only.");
                save();
                emit changed();
                emit failed(*j);
                return pump();
            }
        }
        m_jobs.removeIf([&](const Job &x) { return x.gameId == gameId; });
        save();
        emit changed();
        emit finished(done);
    } else {
        j->state = State::Failed;
        j->error = error;
        const Job lost = *j;
        save();
        emit changed();
        emit failed(lost);
    }
    pump();
}

void Downloads::discard(const Job &given) {
    const Job j = given; // l'originale sta per sparire dalla coda
    m_jobs.removeIf([&](const Job &x) { return x.gameId == j.gameId; });
    save();
    if (j.action != Action::Install || !j.started) {
        emit changed();
        emit cancelled(j);
        return pump();
    }
    m_removing << j.gameId;
    emit changed();
    inBackground(this, [j, home = m_home, dir = m_client.dir()] {
        if (j.source == Source::Epic)
            QFile::remove(dir + u"/epic/tmp/"_s + j.sourceId + u".resume"_s);
        return removeOwnedFolder(j.path, j.gameId, home);
    }, [this, j](bool) {
        m_removing.remove(j.gameId);
        emit changed();
        emit cancelled(j);
        pump();
    });
}

// ---------------------------------------------------------------- disinstallazione

void Downloads::removeGame(const Game &game) {
    const bool here = game.availability == Availability::Installed;
    if (game.source == Source::Gog) {
        // GOG non ha un comando per farlo.
        inBackground(this, [game, here, home = m_home, dir = m_client.dir()] {
            const bool ours = here && ownsFolder(game.installDir, game.id);
            if (ours && !removeOwnedFolder(game.installDir, game.id, home))
                return std::pair{tr("Some files could not be deleted. They are in: %1").arg(game.installDir), QString()};
            QFile::remove(dir + u"/gog/heroic_gogdl/manifests/"_s + game.sourceId);
            dropGogInstalled(dir, game.sourceId);
            return std::pair{QString(), ours || !here ? QString() : game.installDir};
        }, [this, game](const std::pair<QString, QString> &r) { removed(game, r.first, r.second); });
        return;
    }
    QStringList arguments{u"uninstall"_s, game.sourceId};
    if (game.source == Source::Epic) {
        arguments.prepend(u"-y"_s);
        if (!here)
            arguments << u"--keep-files"_s; // il disco non c'è: si dimentica solo l'installazione
    }
    m_client.run(game.source, arguments, 1800, [this, game, here](const StoreClient::Reply &r) {
        inBackground(this, [game, here, dir = m_client.dir()] {
            const bool still = readInstalled(game.source, dir).contains(game.sourceId);
            const bool gone = still || !here || releaseFolder(game.installDir, game.id);
            return std::pair{still, gone};
        }, [this, game, r](std::pair<bool, bool> after) {
            removed(game, after.first ? m_client.explain(game.source, r) : QString(), after.second ? QString() : game.installDir);
        });
    });
}

void Downloads::removed(const Game &game, const QString &error, const QString &leftover) {
    m_removing.remove(game.id);
    m_uninstalls.remove(game.id);
    emit changed();
    emit uninstalled(game.id, error, leftover);
    pump();
}

// ---------------------------------------------------------------- memoria

void Downloads::save() const {
    QJsonArray all;
    for (const auto &j : m_jobs)
        all << QJsonObject{{u"game"_s, j.gameId}, {u"id"_s, j.sourceId}, {u"title"_s, j.title}, {u"source"_s, int(j.source)},
                           {u"action"_s, int(j.action)}, {u"state"_s, int(j.state)}, {u"path"_s, j.path}, {u"native"_s, j.native},
                           {u"language"_s, j.language}, {u"dlcs"_s, j.dlcs}, {u"version"_s, j.version}, {u"bytes"_s, j.bytes},
                           {u"started"_s, j.started}, {u"percent"_s, j.progress.percent}, {u"error"_s, j.error}, {u"marker"_s, j.marker}};
    QSaveFile f(m_client.dir() + u"/downloads.json"_s);
    if (f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(all).toJson()) >= 0)
        f.commit();
}

void Downloads::restore() {
    QFile f(m_client.dir() + u"/downloads.json"_s);
    if (!f.open(QIODevice::ReadOnly))
        return;
    for (const auto &value : QJsonDocument::fromJson(f.readAll()).array()) {
        const auto o = value.toObject();
        Job j;
        j.gameId = o["game"_L1].toString();
        j.sourceId = o["id"_L1].toString();
        j.title = o["title"_L1].toString();
        j.source = static_cast<Source>(o["source"_L1].toInt());
        j.action = static_cast<Action>(o["action"_L1].toInt());
        j.state = static_cast<State>(o["state"_L1].toInt());
        j.path = o["path"_L1].toString();
        j.native = o["native"_L1].toBool();
        j.language = o["language"_L1].toString();
        j.dlcs = o["dlcs"_L1].toBool(true);
        j.version = o["version"_L1].toString();
        j.bytes = o["bytes"_L1].toInteger();
        j.started = o["started"_L1].toBool();
        j.progress.percent = o["percent"_L1].toDouble(-1);
        j.error = o["error"_L1].toString();
        j.marker = o["marker"_L1].toString();
        if (!isStore(j.source) || j.sourceId.isEmpty() || !QDir::isAbsolutePath(j.path) || find(j.gameId))
            continue;
        if (j.state == State::Running || j.state == State::Stopping) {
            // Grafite si è chiuso di colpo: due download nella stessa cartella la rovinerebbero.
            signalProcesses(processesWithMarker(j.marker), SIGKILL);
            j.state = State::Queued;
        }
        m_jobs << j;
    }
    emit changed();
    pump();
}

void Downloads::shutdown() {
    if (std::exchange(m_quitting, true) || !m_process)
        return;
    interrupt(m_wish);
    if (m_process && !m_process->waitForFinished(8000)) {
        kill();
        if (m_process)
            m_process->waitForFinished(2000);
    }
}

} // namespace grafite
