#include "core/launcher.h"

#include "core/processes.h"
#include "core/shellwords.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QUuid>
#include <csignal>

namespace grafite {
namespace {

QString tr(const char *text) { return QCoreApplication::translate("Launcher", text); }

qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

bool splitAssignment(const QString &word, std::pair<QString, QString> &out) {
    static const QRegularExpression assignment(QStringLiteral("^([A-Za-z_][A-Za-z0-9_]*)=(.*)$"),
                                               QRegularExpression::DotMatchesEverythingOption);
    const auto m = assignment.match(word);
    if (!m.hasMatch())
        return false;
    out = {m.captured(1), m.captured(2)};
    return true;
}

QString folderOf(const QString &file) { return QFileInfo(file).absolutePath(); }

} // namespace

const Runner *runnerFor(const Game &game, const LaunchContext &context) {
    for (const QString &id : {game.runner, context.defaultRunnerId})
        if (!id.isEmpty())
            for (const auto &r : context.runners)
                if (r.id == id)
                    return &r;
    return defaultRunner(context.runners);
}

QString prefixFor(const Game &game, const LaunchContext &context) {
    if (!game.prefix.isEmpty())
        return game.prefix;
    QString name = game.id;
    static const QRegularExpression unsafe(QStringLiteral("[^A-Za-z0-9._-]"));
    return context.prefixRoot + u'/' + name.replace(unsafe, QStringLiteral("_"));
}

QString driveC(const QString &prefix) {
    const QString proton = prefix + QStringLiteral("/pfx/drive_c");
    return QFileInfo::exists(proton) ? proton : prefix + QStringLiteral("/drive_c");
}

LaunchSpec buildLaunch(const Game &game, const LaunchContext &context) {
    LaunchSpec spec;
    QStringList command;

    if (game.kind == Kind::Steam) {
        const SteamInstall *steam = nullptr;
        for (const auto &s : context.steam)
            if (!steam || s.root == game.program)
                steam = &s;
        if (!steam) {
            spec.error = tr("Steam is not installed. Install it to play this game.");
            return spec;
        }
        // Steam applica da sé le sue opzioni di avvio e di compatibilità.
        command = steam->command;
        command << QStringLiteral("-silent") << QStringLiteral("steam://rungameid/") + game.sourceId;
        spec.program = command.takeFirst();
        spec.arguments = command;
        return spec;
    }

    if (game.program.isEmpty()) {
        spec.error = tr("This game has no file to start. Choose one in its launch settings.");
        return spec;
    }
    if (QDir::isAbsolutePath(game.program))
        spec.workingDir = folderOf(game.program);
    if (!game.workingDir.isEmpty())
        spec.workingDir = game.workingDir;

    switch (game.kind) {
    case Kind::Windows: {
        const Runner *runner = runnerFor(game, context);
        if (!runner) {
            spec.error = tr("Windows games need Proton or Wine. Install one, then try again.");
            return spec;
        }
        spec.prefix = prefixFor(game, context);
        QStringList target{game.program};
        const QString suffix = QFileInfo(game.program).suffix().toLower();
        if (suffix == u"msi")
            target = {QStringLiteral("msiexec"), QStringLiteral("/i"), game.program};
        else if (suffix == u"bat" || suffix == u"cmd")
            target = {QStringLiteral("cmd"), QStringLiteral("/c"), game.program};
        else if (suffix == u"lnk")
            target = {QStringLiteral("start"), QStringLiteral("/wait"), QStringLiteral("/unix"), game.program};

        if (runner->type == Runner::Type::Wine) {
            spec.environment << std::pair{QStringLiteral("WINEPREFIX"), spec.prefix};
            command << runner->path << target;
        } else if (!context.tools.umu.isEmpty()) {
            spec.environment << std::pair{QStringLiteral("WINEPREFIX"), spec.prefix}
                             << std::pair{QStringLiteral("PROTONPATH"), runner->path}
                             << std::pair{QStringLiteral("GAMEID"), QStringLiteral("umu-default")};
            command << context.tools.umu << target;
        } else {
            const QString client = context.steam.isEmpty() ? spec.prefix : context.steam.first().root;
            spec.environment << std::pair{QStringLiteral("STEAM_COMPAT_DATA_PATH"), spec.prefix}
                             << std::pair{QStringLiteral("STEAM_COMPAT_CLIENT_INSTALL_PATH"), client};
            command << runner->path + QStringLiteral("/proton") << QStringLiteral("waitforexitandrun") << target;
        }
        break;
    }
    case Kind::Rom: {
        const QString suffix = QFileInfo(game.program).suffix().toLower();
        const Emulator *emulator = nullptr;
        for (const auto &e : context.emulators)
            if (!e.command.isEmpty() && (e.id == game.runner || (!emulator && e.extensions.contains(suffix))))
                emulator = &e;
        if (!emulator) {
            spec.error = tr("No installed emulator opens this file. Install one, or choose it in the launch settings.");
            return spec;
        }
        command << emulator->command << game.program;
        break;
    }
    default:
        command << game.program;
    }
    command << splitWords(game.arguments);

    if (game.fpsLimit > 0) {
        const QString limit = QString::number(game.fpsLimit);
        if (game.kind == Kind::Windows) // i traduttori di DirectX sanno rallentare da sé
            spec.environment << std::pair{QStringLiteral("DXVK_FRAME_RATE"), limit} << std::pair{QStringLiteral("VKD3D_FRAME_RATE"), limit};
        if (game.mangohud)
            spec.environment << std::pair{QStringLiteral("MANGOHUD_CONFIG"), QStringLiteral("read_cfg,fps_limit=") + limit};
    }
    for (const auto &gpu : context.gpus)
        if (gpu.id == game.gpu && gpu.nvidia)
            spec.environment << std::pair{QStringLiteral("__NV_PRIME_RENDER_OFFLOAD"), QStringLiteral("1")}
                             << std::pair{QStringLiteral("__GLX_VENDOR_LIBRARY_NAME"), QStringLiteral("nvidia")}
                             << std::pair{QStringLiteral("__VK_LAYER_NV_optimus"), QStringLiteral("NVIDIA_only")};
        else if (gpu.id == game.gpu)
            spec.environment << std::pair{QStringLiteral("DRI_PRIME"), gpu.id};

    for (const auto &line : game.environment.split(u'\n', Qt::SkipEmptyParts)) {
        std::pair<QString, QString> variable;
        if (splitAssignment(line.trimmed(), variable))
            spec.environment << variable;
    }

    // Come in Steam: ciò che precede %command% lo avvolge, ciò che segue viene passato
    // al gioco, e senza %command% viene passato tutto al gioco.
    QStringList wrappers;
    const QStringList options = splitWords(game.launchOptions);
    const auto at = options.indexOf(QStringLiteral("%command%"));
    for (const auto &word : options.mid(0, qMax<qsizetype>(at, 0))) {
        std::pair<QString, QString> variable;
        if (wrappers.isEmpty() && splitAssignment(word, variable))
            spec.environment << variable;
        else
            wrappers << word;
    }
    command << options.mid(at + 1);

    QStringList full;
    if (game.gamemode && !context.tools.gamemode.isEmpty())
        full << context.tools.gamemode;
    if (game.gamescope && !context.tools.gamescope.isEmpty()) {
        const QStringList chosen = splitWords(game.gamescopeArgs);
        full << context.tools.gamescope << chosen;
        if (game.fpsLimit > 0 && !chosen.contains(QStringLiteral("-r")))
            full << QStringLiteral("-r") << QString::number(game.fpsLimit);
        full << QStringLiteral("--");
    }
    if (game.mangohud && !context.tools.mangohud.isEmpty())
        full << context.tools.mangohud;
    full << wrappers << command;
    if (game.terminal)
        full = QStringList{QStringLiteral("x-terminal-emulator"), QStringLiteral("-e")} + full;

    if (!game.beforeRun.trimmed().isEmpty() || !game.afterRun.trimmed().isEmpty())
        // Li esegue la shell che avvia il gioco, non Grafite: così il secondo parte anche se intanto Grafite è stato chiuso,
        // o se il gioco viene fermato (il segnale arriva a tutti, e la shell aspetta comunque la fine).
        full = QStringList{QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                           QStringLiteral("trap : TERM; [ -z \"$1\" ] || /bin/sh -c \"$1\"; after=$2; shift 2; \"$@\"; code=$?; [ -z \"$after\" ] || /bin/sh -c \"$after\"; exit $code"),
                           QStringLiteral("grafite"), game.beforeRun.trimmed(), game.afterRun.trimmed()} + full;

    spec.program = full.takeFirst();
    spec.arguments = full;
    return spec;
}

Launcher::Launcher(Database &db, QString logDir, QObject *parent)
    : QObject(parent), m_db(db), m_logDir(std::move(logDir)) {
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &Launcher::poll);
}

QString Launcher::logPath(const QString &gameId) const {
    QString name = gameId;
    static const QRegularExpression unsafe(QStringLiteral("[^A-Za-z0-9._-]"));
    return m_logDir + u'/' + name.replace(unsafe, QStringLiteral("_")) + QStringLiteral(".log");
}

QString Launcher::launch(const Game &game) { return start(game, false); }

QString Launcher::launchTransient(Game game, const QString &id) {
    game.prefix = prefixFor(game, m_context);
    game.id = id;
    return start(game, true);
}

QString Launcher::start(const Game &game, bool transient) {
    if (m_active.contains(game.id))
        return tr("This game is already running.");
    const LaunchSpec spec = buildLaunch(game, m_context);
    if (!spec.ok())
        return spec.error;
    if (game.kind != Kind::Steam && QDir::isAbsolutePath(game.program) && !QFileInfo::exists(game.program))
        return tr("The file is missing. The disk may be unplugged, or the game was moved:") + u'\n' + game.program;

    if (!spec.prefix.isEmpty())
        QDir().mkpath(spec.prefix);
    QDir().mkpath(m_logDir);

    Active a;
    a.game = game;
    a.transient = transient;
    a.requestedAt = now();
    a.marker = QUuid::createUuid().toString(QUuid::WithoutBraces);

    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto &[name, value] : spec.environment)
        env.insert(name, value);
    if (game.kind != Kind::Steam) // Steam resta aperto dopo il gioco: con il marcatore non finirebbe mai
        env.insert(QLatin1String(kMarkerVariable), a.marker);
    process.setProcessEnvironment(env);
    process.setProgram(spec.program);
    process.setArguments(spec.arguments);
    if (!spec.workingDir.isEmpty() && QFileInfo::exists(spec.workingDir))
        process.setWorkingDirectory(spec.workingDir);
    const QString log = logPath(game.id);
    QFile::remove(log);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setStandardOutputFile(log);
    if (!process.startDetached())
        return tr("Could not start %1. Check that it exists and can be run.").arg(spec.program);

    if (game.kind != Kind::Steam) {
        a.state = State::Running;
        a.startedAt = a.requestedAt;
        if (!transient)
            a.sessionId = m_db.startSession(game.id, a.marker, a.startedAt);
    }
    m_active.insert(game.id, a);
    m_timer.start();
    if (a.state == State::Running)
        emit started(game.id);
    emit changed();
    return {};
}

QList<qint64> Launcher::pidsOf(const Active &a) const {
    return a.game.kind == Kind::Steam ? processesOfSteamGame(a.game.sourceId) : processesWithMarker(a.marker);
}

void Launcher::poll() {
    const qint64 t = now();
    for (const QString &id : m_active.keys()) {
        Active &a = m_active[id];
        const auto pids = pidsOf(a);
        if (!pids.isEmpty()) {
            a.misses = 0;
            if (a.state == State::Starting) {
                a.state = State::Running;
                a.startedAt = t;
                a.sessionId = m_db.startSession(id, a.marker, t);
                emit started(id);
                emit changed();
            }
            if (a.sessionId)
                m_db.touchSession(a.sessionId, t);
            if (a.state == State::Stopping && t - a.stopRequestedAt >= 8)
                signalProcesses(pids, SIGKILL);
            continue;
        }
        if (a.state == State::Starting) {
            // Steam potrebbe aggiornarsi o chiedere qualcosa prima.
            if (t - a.requestedAt > kSteamTimeoutSeconds || a.stopRequestedAt)
                close(id, false);
            continue;
        }
        if (++a.misses >= 2) // un vuoto è normale mentre un launcher passa la mano al gioco
            close(id, true);
    }
    if (m_active.isEmpty())
        m_timer.stop();
}

void Launcher::close(const QString &gameId, bool ran) {
    const Active a = m_active.take(gameId);
    const qint64 t = now();
    const qint64 seconds = ran ? qMax<qint64>(0, t - a.startedAt) : 0;
    if (a.sessionId)
        m_db.finishSession(a.sessionId, t, a.game.kind != Kind::Steam); // le ore dei suoi giochi le conta Steam
    emit changed();
    emit finished(gameId, seconds, a.transient);
    if (!ran && !a.stopRequestedAt)
        emit problem(gameId, tr("Steam did not start the game. Open Steam to see if it needs something."));
    else if (ran && !a.stopRequestedAt && !a.transient && a.game.kind != Kind::Steam && seconds <= 8)
        emit problem(gameId, tr("The game closed right after starting. Its log may say why."));
}

void Launcher::stop(const QString &gameId) {
    const auto it = m_active.find(gameId);
    if (it == m_active.end())
        return;
    const bool force = it->state == State::Stopping; // chiederlo due volte significa non aspettare oltre
    it->stopRequestedAt = now();
    if (it->state == State::Running)
        it->state = State::Stopping;
    signalProcesses(pidsOf(*it), force ? SIGKILL : SIGTERM);
    emit changed();
}

void Launcher::recover() {
    for (const auto &s : m_db.openSessions()) {
        const auto game = m_db.game(s.gameId);
        if (!game || m_active.contains(s.gameId)) {
            m_db.finishSession(s.id, s.lastSeen, false);
            continue;
        }
        Active a;
        a.game = *game;
        a.marker = s.marker;
        a.state = State::Running;
        a.sessionId = s.id;
        a.startedAt = a.requestedAt = s.startedAt;
        if (pidsOf(a).isEmpty()) {
            // È finito mentre Grafite era chiuso: si conta fino all'ultima volta che è stato visto.
            m_db.finishSession(s.id, s.lastSeen, game->kind != Kind::Steam);
            continue;
        }
        m_active.insert(s.gameId, a);
        m_timer.start();
        emit started(s.gameId);
    }
    emit changed();
}

} // namespace grafite
