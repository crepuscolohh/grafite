#include "ui/storecontroller.h"

#include "core/background.h"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QStorageInfo>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace grafite {
namespace {

constexpr qint64 kFresh = 3600; // l'elenco di un negozio vale un'ora
constexpr int kRemoving = 5;    // dopo gli stati di Downloads::State

QString syncKey(Source s) { return u"synced:"_s + storeInfo(s).key; }

} // namespace

StoreController::StoreController(Database &db, const QString &dataDir, const QString &home, QObject *parent)
    : QObject(parent), m_db(db), m_home(home), m_client(dataDir + u"/stores"_s), m_queue(m_client, dataDir + u"/logs"_s, home) {
    connect(&m_client, &StoreClient::changed, this, &StoreController::changed);
    connect(&m_queue, &Downloads::changed, this, [this] {
        emit downloadsChanged();
        emit tasksChanged();
        if (!m_queue.running())
            for (const int s : std::exchange(m_syncAgain, {}))
                sync(s);
    });
    connect(&m_queue, &Downloads::progressed, this, &StoreController::tasksChanged);
    connect(&m_queue, &Downloads::finished, this, &StoreController::onFinished);
    connect(&m_queue, &Downloads::uninstalled, this, &StoreController::onUninstalled);
    connect(&m_queue, &Downloads::failed, this, [this](const Downloads::Job &j) { emit notice(j.title, j.error, Downloads::logId(j.gameId)); });
    connect(&m_queue, &Downloads::cancelled, this, [this](const Downloads::Job &j) {
        if (j.action == Downloads::Action::Update && j.started)
            emit notice(j.title, tr("The update was stopped half way. The game may not start until you update it."), {});
        else
            emit message(tr("%1: cancelled.").arg(j.title));
        emit gameChanged(j.gameId);
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &StoreController::clipboardChanged);
}

void StoreController::start() {
    if (std::exchange(m_started, true))
        return;
    m_queue.restore();
    syncIfStale();
}

void StoreController::setLanguage(const QString &code) {
    m_locale = QLocale(code);
    emit changed();
    emit downloadsChanged();
    emit tasksChanged();
}

// ---------------------------------------------------------------- stato

QVariantList StoreController::list() const {
    QVariantList out;
    for (const Source s : kStores) {
        const auto a = m_client.account(s);
        const auto tool = storeTool(s, QSysInfo::currentCpuArchitecture());
        const qint64 syncedAt = m_db.setting(syncKey(s)).toLongLong();
        out << QVariantMap{{u"source"_s, int(s)}, {u"name"_s, storeInfo(s).name}, {u"signedIn"_s, a.signedIn}, {u"account"_s, a.name},
                           {u"syncing"_s, a.syncing}, {u"problem"_s, a.problem}, {u"syncedAt"_s, syncedAt},
                           {u"obstacle"_s, m_client.obstacle(s)}, {u"hasTool"_s, m_client.hasTool(s)},
                           {u"tool"_s, tool ? tool->name : QString()}, {u"project"_s, tool ? tool->project : QString()},
                           {u"toolBytes"_s, tool ? tool->bytes : 0}, {u"toolHost"_s, tool ? tool->url.host() : QString()}};
    }
    return out;
}

QString StoreController::currentId() const {
    for (const auto &j : m_queue.jobs())
        if (j.state == Downloads::State::Running || j.state == Downloads::State::Stopping)
            return j.gameId;
    return {};
}

QVariantList StoreController::downloads() const {
    QVariantList out;
    for (const auto &j : m_queue.jobs()) {
        const auto g = game(j.gameId);
        out << QVariantMap{{u"id"_s, j.gameId}, {u"title"_s, g ? g->title : j.title}, {u"cover"_s, g ? g->cover : QString()},
                           {u"icon"_s, g ? g->icon : QString()}, {u"source"_s, int(j.source)}, {u"action"_s, int(j.action)},
                           {u"state"_s, int(j.state)}, {u"path"_s, j.path}, {u"bytes"_s, j.bytes}, {u"error"_s, j.error},
                           {u"started"_s, j.started}};
    }
    return out;
}

QString StoreController::taskText(const Downloads::Job &j) const {
    const bool measured = j.progress.percent >= 0;
    const QString percent = measured ? m_locale.toString(int(j.progress.percent)) + u" %"_s : QString();
    switch (j.state) {
    case Downloads::State::Queued: return measured ? tr("Waiting at %1").arg(percent) : tr("Waiting");
    case Downloads::State::Stopping: return tr("Stopping…");
    case Downloads::State::Paused: return measured ? tr("Paused at %1").arg(percent) : tr("Paused");
    case Downloads::State::Failed: return tr("Stopped by a problem");
    case Downloads::State::Running: break;
    }
    if (j.action == Downloads::Action::Repair || j.rechecking)
        return measured ? tr("Repairing, %1").arg(percent) : tr("Checking the files…");
    if (!measured)
        return tr("Getting ready…");
    if (j.progress.percent >= 100)
        return tr("Finishing…");
    return j.action == Downloads::Action::Update ? tr("Updating, %1").arg(percent) : tr("Downloading, %1").arg(percent);
}

QVariantMap StoreController::tasks() const {
    QVariantMap out;
    for (const auto &j : m_queue.jobs()) {
        QStringList detail;
        if (j.state == Downloads::State::Running) {
            if (j.progress.bytesPerSecond > 0)
                detail << tr("%1/s").arg(m_locale.formattedDataSize(qint64(j.progress.bytesPerSecond), 1, QLocale::DataSizeSIFormat));
            const int left = j.progress.secondsLeft;
            if (left > 0 && j.progress.percent < 100)
                detail << (left < 60 ? tr("less than a minute left") : left < 3600 ? tr("%n minute(s) left", nullptr, left / 60)
                                                                                   : tr("%1 h %2 min left").arg(left / 3600).arg(left / 60 % 60));
        }
        out.insert(j.gameId, QVariantMap{{u"state"_s, int(j.state)}, {u"action"_s, int(j.action)}, {u"percent"_s, j.progress.percent},
                                         {u"text"_s, taskText(j)}, {u"detail"_s, detail.join(u", "_s)}});
    }
    for (const auto &id : m_queue.uninstalls())
        out.insert(id, QVariantMap{{u"state"_s, kRemoving}, {u"action"_s, -1}, {u"percent"_s, -1}, {u"text"_s, tr("Uninstalling…")}, {u"detail"_s, QString()}});
    return out;
}

void StoreController::refreshUpdates() {
    QVariantList out;
    for (const auto &g : m_db.games())
        if (g.updatable() && isStore(g.source) && !m_queue.find(g.id))
            out << QVariantMap{{u"id"_s, g.id}, {u"title"_s, g.title}, {u"cover"_s, g.cover}, {u"icon"_s, g.icon}, {u"source"_s, int(g.source)}};
    if (out != m_updates) {
        m_updates = out;
        emit updatesChanged();
    }
}

StoreController::Installed StoreController::readAllInstalled(const QString &storesDir) {
    Installed out;
    for (const Source s : kStores)
        out.insert(int(s), readInstalled(s, storesDir));
    return out;
}

bool StoreController::applyInstalledGames(const Installed &installed) {
    bool any = false;
    for (const auto &before : m_db.games()) {
        if (!isStore(before.source))
            continue;
        Game g = before;
        applyInstalled(g, installed.value(int(g.source)));
        if (g.availability == before.availability && g.installDir == before.installDir && g.version == before.version &&
            g.program == before.program && g.sizeBytes == before.sizeBytes && g.kind == before.kind && g.store == before.store)
            continue;
        any = m_db.save(g) || any;
    }
    return any;
}

// ---------------------------------------------------------------- accesso

void StoreController::fetchTool(int source) {
    m_client.fetchTool(Source(source), [this, source](const QString &error) { emit toolReady(source, error); });
}

void StoreController::openSignIn(int source) {
    m_client.openSignIn(Source(source), [this, source](const QUrl &page, const QString &error) {
        if (!error.isEmpty())
            return emit signInOpened(source, error);
        const bool ok = QDesktopServices::openUrl(page);
        emit signInOpened(source, ok ? QString() : tr("No browser could be opened. Open this address yourself: %1").arg(page.toString()));
    });
}

QString StoreController::codeInClipboard(int source) const {
    return signInCode(Source(source), QGuiApplication::clipboard()->text(), true);
}

void StoreController::signIn(int source, const QString &text) {
    const QString code = signInCode(Source(source), text, false);
    if (code.isEmpty())
        return emit signedIn(source, tr("There is no sign-in code in this text."));
    m_client.signIn(Source(source), code, [this, source](const QString &error) {
        emit signedIn(source, error);
        if (error.isEmpty())
            sync(source);
    });
}

void StoreController::signOut(int source) {
    const Source s = Source(source);
    const auto &jobs = m_queue.jobs();
    if (std::any_of(jobs.cbegin(), jobs.cend(), [&](const Downloads::Job &j) { return j.source == s; })) {
        emit message(tr("Finish or cancel the %1 downloads first.").arg(storeInfo(s).name));
        return;
    }
    m_client.signOut(s, [this, s](const QString &error) {
        if (!error.isEmpty())
            return emit notice(storeInfo(s).name, error, {});
        m_db.forgetStore(s);
        m_db.setSetting(syncKey(s), {});
        emit changed();
        emit libraryChanged();
        emit message(tr("You are signed out of %1.").arg(storeInfo(s).name));
    });
}

void StoreController::sync(int source) {
    const Source s = Source(source);
    if (!m_client.account(s).signedIn)
        return;
    // nile riscrive il registro dei giochi installati a ogni avvio: durante un download rovinerebbe tutto.
    if (const auto *j = m_queue.find(currentId()); s == Source::Amazon && j && j->source == s) {
        m_syncAgain << source;
        return;
    }
    // Prima il programma: può mancare, o essere di una versione precedente di Grafite.
    m_client.fetchTool(s, [this, s](const QString &error) {
        if (!error.isEmpty() && !m_client.hasTool(s))
            return emit message(error);
        m_client.sync(s, [this, s](const QList<Game> &games, const QString &error) {
            if (!error.isEmpty())
                return; // si legge accanto al nome del negozio
            m_db.mergeScan(s, games);
            m_db.setSetting(syncKey(s), QString::number(QDateTime::currentSecsSinceEpoch()));
            emit changed();
            emit libraryChanged();
            autoUpdate(s);
        });
    });
}

void StoreController::syncAll() {
    for (const Source s : kStores)
        sync(int(s));
}

void StoreController::syncIfStale() {
    if (!m_started)
        return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    for (const Source s : kStores) {
        const auto a = m_client.account(s);
        // Dopo un errore non si insiste a ogni ritorno sulla finestra: si riprova al prossimo avvio o a mano.
        if (a.signedIn && !a.syncing && a.problem.isEmpty() && now - m_db.setting(syncKey(s)).toLongLong() > kFresh)
            sync(int(s));
    }
}

void StoreController::autoUpdate(Source source) {
    if (m_db.setting(u"autoUpdate"_s) != u"1")
        return;
    for (const auto &g : m_db.games())
        if (g.source == source && g.updatable())
            update(g.id);
}

// ---------------------------------------------------------------- installazione

QString StoreController::gamesDir() const { return m_db.setting(u"gamesDir"_s, m_home + u"/Games"_s); }

qint64 StoreController::freeSpace(const QString &path) const {
    // La cartella può non esserci ancora: conta il disco su cui verrà creata.
    QFileInfo at(path);
    while (!at.exists() && at.filePath() != at.path())
        at = QFileInfo(at.path());
    const QStorageInfo disk(at.filePath());
    return disk.isValid() ? disk.bytesAvailable() : 0;
}

void StoreController::plan(const QString &id, bool native, const QString &language) {
    const auto g = game(id);
    if (!g || !isStore(g->source))
        return;
    m_client.plan(*g, native, language, [this, id, native, asked = language](const InstallPlan &p) {
        QVariantList languages, licences;
        for (const auto &code : p.languages) {
            const QLocale l(code);
            QString name = l.language() == QLocale::C ? code : l.nativeLanguageName();
            if (!name.isEmpty())
                name[0] = name[0].toUpper();
            // "Português" e "Português" sarebbero due voci uguali: si aggiunge il paese.
            const auto same = std::count_if(p.languages.cbegin(), p.languages.cend(), [&](const QString &o) { return QLocale(o).language() == l.language(); });
            languages << QVariantMap{{u"id"_s, code}, {u"name"_s, same > 1 && l.language() != QLocale::C ? u"%1 (%2)"_s.arg(name, l.nativeCountryName()) : name}};
        }
        for (const auto &l : p.licences)
            licences << QVariantMap{{u"title"_s, l.title}, {u"url"_s, l.url}};
        emit planned(id, {{u"native"_s, native}, {u"asked"_s, asked}, {u"error"_s, p.error}, {u"download"_s, p.downloadBytes}, {u"disk"_s, p.diskBytes},
                          {u"dlcDownload"_s, p.dlcDownloadBytes}, {u"dlcDisk"_s, p.dlcDiskBytes}, {u"version"_s, p.version},
                          {u"languages"_s, languages}, {u"language"_s, p.language}, {u"dlcs"_s, p.dlcs}, {u"licences"_s, licences}});
    });
}

void StoreController::install(const QString &id, const QVariantMap &o) {
    const auto g = game(id);
    if (!g || !isStore(g->source) || g->availability != Availability::NotInstalled)
        return;
    const QString base = QDir::cleanPath(o.value(u"folder"_s).toString());
    if (!QDir::isAbsolutePath(base) || !QDir().mkpath(base) || !QFileInfo(base).isWritable())
        return emit notice(g->title, tr("Grafite cannot write in this folder:") + u'\n' + base, {});
    Downloads::Job j;
    j.gameId = id;
    j.sourceId = g->sourceId;
    j.title = g->title;
    j.source = g->source;
    j.native = o.value(u"native"_s).toBool();
    j.language = o.value(u"language"_s).toString();
    j.dlcs = o.value(u"dlcs"_s).toBool();
    j.version = o.value(u"version"_s).toString();
    j.bytes = o.value(u"bytes"_s).toLongLong();
    j.path = freeFolder(base, g->title, id);
    auto add = [this, j, base] {
        m_db.setSetting(u"gamesDir"_s, base);
        if (m_queue.add(j))
            emit message(tr("%1 was added to the downloads.").arg(j.title));
        refreshUpdates();
    };
    // Solo se chi usa Grafite le ha accettate nella finestra di installazione.
    if (!o.value(u"licencesAccepted"_s).toBool())
        return add();
    m_client.acceptLicences(*g, [this, add, title = g->title](const QString &error) {
        error.isEmpty() ? add() : emit notice(title, error, {});
    });
}

void StoreController::enqueue(const Game &g, Downloads::Action action) {
    Downloads::Job j;
    j.gameId = g.id;
    j.sourceId = g.sourceId;
    j.title = g.title;
    j.source = g.source;
    j.action = action;
    j.path = g.installDir;
    j.native = g.kind == Kind::Native;
    j.language = g.store["language"_L1].toString(); // come alla prima installazione
    j.dlcs = g.store["withDlcs"_L1].toBool(true);
    if (action == Downloads::Action::Update)
        j.version = g.latest;
    m_queue.add(j);
}

void StoreController::update(const QString &id) {
    const auto g = game(id);
    if (g && isStore(g->source) && g->updatable()) {
        enqueue(*g, Downloads::Action::Update);
        refreshUpdates();
    }
}

void StoreController::updateAll() {
    for (const auto &u : QVariantList(m_updates))
        update(u.toMap().value(u"id"_s).toString());
}

void StoreController::verify(const QString &id) {
    const auto g = game(id);
    if (!g || !isStore(g->source) || g->availability != Availability::Installed)
        return;
    // Con un aggiornamento in attesa nile segnerebbe nuovi i file vecchi, e GOG per Linux aggiornerebbe
    // comunque: in quei casi si aggiorna e basta.
    const bool updateFirst = g->updatable() && (g->source == Source::Amazon || (g->source == Source::Gog && g->kind == Kind::Native));
    enqueue(*g, updateFirst ? Downloads::Action::Update : Downloads::Action::Repair);
    refreshUpdates();
}

void StoreController::onFinished(const Downloads::Job &job) {
    // Cosa c'è adesso sul disco: programma, versione, dimensione.
    inBackground(this, [dir = m_client.dir(), source = job.source] { return readInstalled(source, dir); },
                 [this, job](const QHash<QString, InstalledGame> &installed) {
        auto g = game(job.gameId);
        if (!g)
            return;
        applyInstalled(*g, installed);
        if (job.action != Downloads::Action::Repair)
            g->latest = g->version; // è appena arrivata l'ultima
        g->store[u"language"_s] = job.language;
        g->store[u"withDlcs"_s] = job.dlcs;
        m_db.save(*g);
        emit gameChanged(job.gameId);
        refreshUpdates();
        emit message((job.action == Downloads::Action::Install  ? tr("%1 is ready to play.")
                      : job.action == Downloads::Action::Update ? tr("%1 is up to date.")
                                                                : tr("%1: all files are in order.")).arg(g->title));
    });
}

void StoreController::uninstall(const QString &id, bool withPrefix) {
    const auto g = game(id);
    if (!g || !isStore(g->source) || g->availability == Availability::NotInstalled || (m_inUse && m_inUse(id)))
        return;
    if (withPrefix)
        m_withPrefix << id;
    m_queue.uninstall(*g);
}

void StoreController::onUninstalled(const QString &id, const QString &error, const QString &leftover) {
    const bool withPrefix = m_withPrefix.remove(id);
    auto g = game(id);
    if (!g)
        return;
    if (!error.isEmpty())
        return emit notice(g->title, error, {});
    applyInstalled(*g, {});
    m_db.save(*g);
    emit gameChanged(id);
    refreshUpdates();
    emit uninstalled(id, withPrefix);
    if (leftover.isEmpty())
        emit message(tr("%1 was uninstalled.").arg(g->title));
    else
        emit notice(tr("%1 was uninstalled.").arg(g->title),
                    tr("Files that did not come from the store were left where they are, in case you need them:") + u'\n' + leftover, {});
}

bool StoreController::prepare(const Game &g, std::function<void(const Game &)> ready) {
    if (m_preparing.contains(g.id))
        return false;
    m_preparing << g.id;
    m_client.prepare(g, [this, ready = std::move(ready)](const Game &game, const QString &error) {
        m_preparing.remove(game.id);
        error.isEmpty() ? ready(game) : emit notice(game.title, error, {});
    });
    return true;
}

} // namespace grafite
