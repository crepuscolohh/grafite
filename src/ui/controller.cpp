#include "ui/controller.h"

#include "core/desktopentries.h"
#include "core/peicon.h"
#include "core/shellwords.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrlQuery>
#include <QUuid>

namespace grafite {
namespace {

QString openDatabasePath(const QString &dataDir) {
    QDir().mkpath(dataDir);
    return dataDir + QStringLiteral("/library.db");
}

bool on(const QString &value) { return value == u"1"; }

QString installKey(const QString &id) { return QStringLiteral("install:") + id; }

// Programmi presenti in un prefix, cercati solo dove gli installer li mettono di solito.
QList<Candidate> installedPrograms(const QString &prefix) {
    const QString c = driveC(prefix);
    QList<Candidate> out;
    for (const auto &dir : QDir(c).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString name = dir.fileName().toLower();
        if (name == u"windows" || name == u"users" || name == u"programdata")
            continue;
        out << programsIn(dir.filePath(), 6);
    }
    static const QStringList system{QStringLiteral("/Internet Explorer/"), QStringLiteral("/Windows Media Player/"),
                                    QStringLiteral("/Windows NT/"), QStringLiteral("/Common Files/")};
    out.removeIf([](const Candidate &p) {
        for (const auto &s : system)
            if (p.path.contains(s))
                return true;
        return p.type != FileType::Windows;
    });
    return out;
}

} // namespace

Controller::Controller(const QString &dataDir, const QString &home, QObject *parent)
    : QObject(parent), m_dataDir(dataDir), m_home(home), m_db(openDatabasePath(dataDir)), m_filter(&m_model),
      m_launcher(m_db, dataDir + QStringLiteral("/logs")), m_artwork(dataDir + QStringLiteral("/art")),
      m_stores(m_db, dataDir, home) {
    // I registri dei giochi possono contenere dati personali.
    QDir().mkpath(dataDir + QStringLiteral("/logs"));
    QFile::setPermissions(dataDir + QStringLiteral("/logs"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    m_launcher.context().prefixRoot = m_db.setting(QStringLiteral("prefixRoot"), dataDir + QStringLiteral("/prefixes"));
    m_launcher.context().defaultRunnerId = m_db.setting(QStringLiteral("defaultRunner"));
    m_menuDirs = applicationDirs();
    m_language = languageCode();
    m_filter.setOrder(m_db.setting(QStringLiteral("order"), QStringLiteral("title")));
    m_filter.setOnce(on(m_db.setting(QStringLiteral("mergeTwins"))));

    connect(&m_launcher, &Launcher::changed, this, [this] {
        QSet<QString> running;
        for (const auto &a : m_launcher.active())
            running << a.game.id;
        m_model.setRunning(running);
        emit activeChanged();
        emit currentChanged();
    });
    connect(&m_launcher, &Launcher::started, this, [this](const QString &id) {
        changedGame(id);
        if (id.startsWith(u"install:") || id.startsWith(u"tool:"))
            return;
        emit gameStarted(id);
        if (on(m_db.setting(QStringLiteral("minimize"))))
            emit minimizeRequested();
    });
    connect(&m_launcher, &Launcher::finished, this, &Controller::onFinished);
    connect(&m_launcher, &Launcher::problem, this, [this](const QString &id, const QString &text) {
        const auto g = m_db.game(id);
        emit failed(g ? g->title : QString(), text, id);
    });

    m_stores.setInUse([this](const QString &id) { return m_launcher.isActive(id); });
    connect(&m_stores, &StoreController::libraryChanged, this, [this] {
        reload();
        fetchMissingArt();
    });
    connect(&m_stores, &StoreController::gameChanged, this, [this](const QString &id) {
        changedGame(id);
        m_filter.refilter();
    });
    connect(&m_stores, &StoreController::uninstalled, this, [this](const QString &id, bool withPrefix) {
        if (const auto g = m_db.game(id); g && withPrefix)
            trashPrefix(*g);
    });
    connect(&m_stores, &StoreController::message, this, &Controller::message);
    connect(&m_stores, &StoreController::notice, this, &Controller::failed);

    m_rescanSoon.setSingleShot(true);
    m_rescanSoon.setInterval(1500);
    connect(&m_rescanSoon, &QTimer::timeout, this, &Controller::rescan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_rescanSoon, qOverload<>(&QTimer::start));
    reload();
    m_launcher.recover(); // giochi rimasti aperti mentre Grafite era chiuso
}

Controller::~Controller() { *m_alive = false; }

void Controller::setPro(ProModule &pro) {
    m_pro = &pro;
    m_model.setJudge([this](const Game &game, const QJsonObject &rules) { return m_pro->obeys(game, rules); });
    reload();
}

// ---------------------------------------------------------------- scansioni

Controller::Scan Controller::scan(const QString &home, const QStringList &menuDirs, const QString &language, const QHash<QString, QString> &manual, const QString &storesDir, const QString &runnersDir) {
    Scan s;
    s.steam = findSteamInstalls(home);
    QStringList roots;
    QHash<QString, qsizetype> index;
    for (const auto &install : s.steam) {
        roots << install.root;
        for (const auto &lib : steamLibraries(install.root))
            s.libraryPaths << lib.path;
        for (const auto &g : scanSteam(install)) {
            const auto it = index.constFind(g.id);
            if (it == index.cend()) {
                index.insert(g.id, s.steamGames.size());
                s.steamGames << g;
            } else if (g.availability < s.steamGames[*it].availability) {
                s.steamGames[*it] = g; // con due Steam vale quello dove il gioco è installato
            }
        }
    }
    s.libraryPaths.removeDuplicates();
    s.menuGames = scanMenu(menuDirs, language);
    s.runners = findRunners(home, roots, s.libraryPaths, runnersDir);
    s.emulators = knownEmulators();
    s.gpus = findGpus();
    s.tools = findTools();
    for (auto it = manual.cbegin(); it != manual.cend(); ++it)
        s.manualPresent.insert(it.key(), QFileInfo::exists(it.value()));
    s.installed = StoreController::readAllInstalled(storesDir);
    return s;
}

void Controller::startScan(std::function<void(const Scan &)> done) {
    if (m_scanning) {
        m_scanAgain = true;
        return;
    }
    m_scanning = true;
    m_lastScan = QDateTime::currentSecsSinceEpoch();
    emit scanningChanged();
    QHash<QString, QString> manual;
    for (const auto &g : m_model.games())
        if (g.source == Source::Manual)
            manual.insert(g.id, g.program);
    // I dischi esterni possono metterci secondi a svegliarsi: mai nel thread dell'interfaccia.
    QThreadPool::globalInstance()->start([this, alive = m_alive, home = m_home, menuDirs = m_menuDirs, language = languageCode(), manual, stores = m_stores.storesDir(), runners = runnersDir(),
                                          done = std::move(done)] {
        const Scan result = scan(home, menuDirs, language, manual, stores, runners);
        QMetaObject::invokeMethod(qApp, [this, alive, result, done] {
            if (!*alive)
                return;
            m_scanning = false;
            applySystem(result);
            done(result);
            emit scanningChanged();
            if (std::exchange(m_scanAgain, false))
                m_rescanSoon.start();
        }, Qt::QueuedConnection);
    });
}

void Controller::applySystem(const Scan &s) {
    auto &c = m_launcher.context();
    c.steam = s.steam;
    c.runners = s.runners;
    c.emulators = s.emulators;
    c.gpus = s.gpus;
    c.tools = s.tools;
    watch(s);
    emit systemChanged();
}

void Controller::watch(const Scan &s) {
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    QStringList dirs;
    for (const auto &lib : s.libraryPaths)
        dirs << lib + QStringLiteral("/steamapps");
    dirs << m_menuDirs;
    const QString user = QFileInfo(m_home).fileName();
    dirs << QStringLiteral("/media/") + user << QStringLiteral("/run/media/") + user; // dischi collegati e scollegati
    dirs.removeIf([](const QString &d) { return !QFileInfo::exists(d); });
    if (!dirs.isEmpty())
        m_watcher.addPaths(dirs);
}

void Controller::storeIcons(QList<Game> &games) {
    for (auto &g : games) {
        const QString name = g.icon;
        if (name.isEmpty())
            continue;
        const auto known = m_db.game(g.id);
        if (known && QFileInfo::exists(known->icon)) {
            g.icon = known->icon;
            continue;
        }
        const QIcon icon = QDir::isAbsolutePath(name) ? QIcon(name) : QIcon::fromTheme(name);
        g.icon = icon.isNull() ? QString() : m_artwork.store(icon.pixmap(256, 256).toImage(), g.id + QStringLiteral("-icon"));
    }
}

void Controller::merge(const Scan &s, bool steam, bool menu) {
    if (steam)
        m_db.mergeScan(Source::Steam, s.steamGames);
    if (menu) {
        auto games = s.menuGames;
        storeIcons(games);
        m_db.mergeScan(Source::Menu, games);
    }
    for (auto it = s.manualPresent.cbegin(); it != s.manualPresent.cend(); ++it) {
        auto g = m_db.game(it.key());
        const auto now = it.value() ? Availability::Installed : Availability::Unavailable;
        if (g && g->availability != now) {
            g->availability = now;
            m_db.save(*g);
        }
    }
    m_stores.applyInstalledGames(s.installed);
    reload();
    fetchMissingArt();
}

void Controller::rescan() {
    if (firstRun())
        return;
    startScan([this](const Scan &s) {
        merge(s, on(m_db.setting(QStringLiteral("useSteam"), QStringLiteral("1"))),
              on(m_db.setting(QStringLiteral("useMenu"), QStringLiteral("1"))));
        m_stores.syncIfStale();
    });
}

void Controller::rescanIfStale() {
    if (QDateTime::currentSecsSinceEpoch() - m_lastScan > 60)
        rescan();
}

void Controller::restoreRemoved() {
    m_db.clearIgnored();
    rescan();
    m_stores.syncAll();
}

void Controller::detect() {
    startScan([this](const Scan &s) {
        m_detected = s;
        storeIcons(m_detected.menuGames);
        QVariantList menu;
        for (const auto &g : std::as_const(m_detected.menuGames))
            menu << QVariantMap{{QStringLiteral("id"), g.sourceId}, {QStringLiteral("title"), g.title}, {QStringLiteral("icon"), g.icon}};
        int ready = 0, unplugged = 0, before = 0, noCover = int(menu.size());
        for (const auto &g : s.steamGames) {
            noCover += g.cover.isEmpty();
            ready += g.availability == Availability::Installed;
            unplugged += g.availability == Availability::Unavailable;
            before += g.availability == Availability::NotInstalled;
        }
        emit detected({{QStringLiteral("steam"), steamLabels()}, {QStringLiteral("ready"), ready},
                       {QStringLiteral("unplugged"), unplugged}, {QStringLiteral("before"), before},
                       {QStringLiteral("noCover"), noCover}, {QStringLiteral("menu"), menu}});
    });
}

void Controller::finishWelcome(bool steam, const QStringList &menuIds, bool onlineArt) {
    m_db.setSetting(QStringLiteral("useSteam"), steam ? QStringLiteral("1") : QStringLiteral("0"));
    m_db.setSetting(QStringLiteral("useMenu"), QStringLiteral("1"));
    m_db.setSetting(QStringLiteral("language"), languageCode()); // anche se è rimasta l'inglese: da qui in poi è una scelta
    m_db.setSetting(QStringLiteral("onlineArt"), onlineArt ? QStringLiteral("1") : QStringLiteral("0"));
    for (const auto &g : std::as_const(m_detected.menuGames))
        if (!menuIds.contains(g.sourceId))
            m_db.ignore(Source::Menu, g.sourceId);
    m_db.setSetting(QStringLiteral("welcomed"), QStringLiteral("1"));
    merge(m_detected, steam, true);
    emit settingsChanged();
}

void Controller::reload() {
    QHash<qint64, QJsonObject> rules;
    for (const auto &c : m_db.collections())
        if (!c.rules.isEmpty())
            rules.insert(c.id, m_pro->cleanRules(c.rules));
    m_model.setRules(rules);
    m_model.reset(m_db.games(), m_db.memberships());
    m_filter.refilter();
    m_stores.refreshUpdates();
    emit libraryChanged();
    emit currentChanged();
}

void Controller::changedGame(const QString &id) {
    if (const auto g = m_db.game(id))
        m_model.update(*g);
    if (m_filter.section().startsWith(u"collection:")) // una raccolta intelligente può averlo perso o guadagnato
        m_filter.refilter();
    emit libraryChanged();
    if (id == m_currentId)
        emit currentChanged();
}

// ---------------------------------------------------------------- lettura

QVariantMap Controller::counts() const {
    QVariantMap out;
    QStringList sections{QStringLiteral("all"),    QStringLiteral("favorites"), QStringLiteral("recent"),
                         QStringLiteral("ready"),  QStringLiteral("hidden"),    QStringLiteral("source:0"),
                         QStringLiteral("source:1"), QStringLiteral("source:2"), QStringLiteral("source:3"),
                         QStringLiteral("source:4"), QStringLiteral("source:5")};
    for (const auto &section : sections) {
        int n = 0;
        const bool once = m_filter.once() && !section.startsWith(u"source:") && section != u"hidden";
        for (const auto &g : m_model.games())
            n += GameFilter::matches(g, m_model, section) && !(once && m_model.isSpare(g.id));
        out.insert(section, n);
    }
    return out;
}

QVariantList Controller::collections() {
    QVariantList out;
    for (const auto &c : m_db.collections()) {
        int count = c.count;
        if (!c.rules.isEmpty()) {
            if (!m_pro->status().included())
                continue; // chi la riempie non c'è
            count = 0;
            for (const auto &g : m_model.games())
                count += !g.hidden && m_model.isMember(g, c.id);
        }
        out << QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("name"), c.name}, {QStringLiteral("count"), count},
                           {QStringLiteral("smart"), !c.rules.isEmpty()}, {QStringLiteral("rules"), c.rules.toVariantMap()}};
    }
    return out;
}

QVariantMap Controller::highlight() const {
    const Game *best = nullptr;
    for (const auto &g : m_model.games())
        if (!g.hidden && g.lastPlayed && g.availability == Availability::Installed && (!best || g.lastPlayed > best->lastPlayed))
            best = &g;
    if (!best)
        return {};
    return {{QStringLiteral("id"), best->id},       {QStringLiteral("title"), best->title},
            {QStringLiteral("hero"), best->hero},   {QStringLiteral("cover"), best->cover},
            {QStringLiteral("icon"), best->icon},   {QStringLiteral("lastPlayed"), best->lastPlayed},
            {QStringLiteral("playSeconds"), best->playSeconds}};
}

void Controller::setCurrentId(const QString &id) {
    if (id == m_currentId)
        return;
    m_currentId = id;
    emit currentChanged();
}

QVariantMap Controller::current() {
    const Game *g = m_model.find(m_currentId);
    if (!g)
        return {};
    QVariantList memberOf;
    for (const qint64 c : m_db.collectionsOf(g->id))
        memberOf << c;
    QVariantList twins;
    for (const auto &id : m_model.twins(g->id))
        if (const Game *t = m_model.find(id))
            twins << QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("source"), int(t->source)}, {QStringLiteral("ready"), t->availability == Availability::Installed}};
    const auto &context = m_launcher.context();
    const Runner *runner = runnerFor(*g, context);
    const bool store = isStore(g->source);
    const LaunchSpec spec = buildLaunch(store ? withStoreArguments(*g) : *g, context);
    return {{QStringLiteral("id"), g->id},
            {QStringLiteral("title"), g->title},
            {QStringLiteral("source"), int(g->source)},
            {QStringLiteral("kind"), int(g->kind)},
            {QStringLiteral("availability"), int(g->availability)},
            {QStringLiteral("program"), g->program},
            {QStringLiteral("arguments"), g->arguments},
            {QStringLiteral("workingDir"), g->workingDir},
            {QStringLiteral("installDir"), g->installDir},
            {QStringLiteral("sizeBytes"), g->sizeBytes},
            {QStringLiteral("runner"), g->runner},
            {QStringLiteral("runnerName"), runner ? runner->name : QString()},
            {QStringLiteral("prefix"), g->prefix},
            {QStringLiteral("prefixPath"), prefixFor(*g, context)},
            {QStringLiteral("ownPrefix"), g->kind == Kind::Windows && prefixFor(*g, context).startsWith(context.prefixRoot + u'/') &&
                                              QFileInfo::exists(prefixFor(*g, context))},
            {QStringLiteral("environment"), g->environment},
            {QStringLiteral("launchOptions"), g->launchOptions},
            {QStringLiteral("gamemode"), g->gamemode},
            {QStringLiteral("mangohud"), g->mangohud},
            {QStringLiteral("gamescope"), g->gamescope},
            {QStringLiteral("gamescopeArgs"), g->gamescopeArgs},
            {QStringLiteral("terminal"), g->terminal},
            {QStringLiteral("gpu"), g->gpu},
            {QStringLiteral("fpsLimit"), g->fpsLimit},
            {QStringLiteral("beforeRun"), g->beforeRun},
            {QStringLiteral("afterRun"), g->afterRun},
            {QStringLiteral("status"), int(g->status)},
            {QStringLiteral("rating"), g->rating},
            {QStringLiteral("twins"), twins},
            {QStringLiteral("cover"), g->cover},
            {QStringLiteral("hero"), g->hero},
            {QStringLiteral("icon"), g->icon},
            {QStringLiteral("favorite"), g->favorite},
            {QStringLiteral("hidden"), g->hidden},
            {QStringLiteral("notes"), g->notes},
            {QStringLiteral("lastPlayed"), g->lastPlayed},
            {QStringLiteral("playSeconds"), g->playSeconds},
            {QStringLiteral("collections"), memberOf},
            {QStringLiteral("store"), store},
            {QStringLiteral("version"), g->version},
            {QStringLiteral("updatable"), g->updatable()},
            {QStringLiteral("blocked"), g->store.value(QLatin1String("blocked")).toString()},
            {QStringLiteral("platforms"), g->store.value(QLatin1String("platforms")).toVariant()},
            {QStringLiteral("running"), m_launcher.isActive(g->id)},
            {QStringLiteral("hasLog"), QFileInfo::exists(m_launcher.logPath(g->id))},
            {QStringLiteral("command"), spec.ok() ? joinWords(QStringList{spec.program} + spec.arguments) : spec.error}};
}

QVariantList Controller::active() const {
    QVariantList out;
    for (const auto &a : m_launcher.active())
        out << QVariantMap{{QStringLiteral("id"), a.game.id}, {QStringLiteral("title"), a.game.title},
                           {QStringLiteral("state"), int(a.state)}, {QStringLiteral("startedAt"), a.startedAt},
                           {QStringLiteral("transient"), a.transient}};
    return out;
}

QVariantList Controller::runners() const {
    QVariantList out;
    for (const auto &r : m_launcher.context().runners)
        out << QVariantMap{{QStringLiteral("id"), r.id}, {QStringLiteral("name"), r.name}};
    return out;
}

QVariantList Controller::emulators() const {
    QVariantList out;
    for (const auto &e : m_launcher.context().emulators)
        out << QVariantMap{{QStringLiteral("id"), e.id}, {QStringLiteral("name"), e.name},
                           {QStringLiteral("installed"), !e.command.isEmpty()}};
    return out;
}

QVariantList Controller::gpus() const {
    QVariantList out;
    for (const auto &g : m_launcher.context().gpus)
        out << QVariantMap{{QStringLiteral("id"), g.id}, {QStringLiteral("name"), g.name}};
    return out;
}

QVariantMap Controller::tools() const {
    const auto &t = m_launcher.context().tools;
    return {{QStringLiteral("umu"), !t.umu.isEmpty()}, {QStringLiteral("gamemode"), !t.gamemode.isEmpty()},
            {QStringLiteral("mangohud"), !t.mangohud.isEmpty()}, {QStringLiteral("gamescope"), !t.gamescope.isEmpty()},
            {QStringLiteral("winetricks"), !t.winetricks.isEmpty()}};
}

QStringList Controller::steamLabels() const {
    QStringList out;
    for (const auto &s : m_launcher.context().steam)
        out << s.label;
    return out;
}

bool Controller::firstRun() { return !on(m_db.setting(QStringLiteral("welcomed"))); }

// La lingua scelta, o l'inglese. Chi ha una libreria nata prima che l'inglese fosse la lingua iniziale, e non ha mai
// scelto, tiene quella del sistema come ha sempre visto.
QString Controller::languageCode() {
    QString code = m_db.setting(QStringLiteral("language"));
    if (code.isEmpty() && !firstRun())
        code = QLocale::system().name().section(u'_', 0, 0);
    const QString file = QStringLiteral("/i18n/%1.json").arg(code);
    return !code.isEmpty() && (QFileInfo::exists(u':' + file) || QFileInfo::exists(m_dataDir + file)) ? code : QStringLiteral("en");
}

QVariantMap Controller::settings() {
    auto get = [&](const char *key, const char *fallback = "") {
        return m_db.setting(QString::fromLatin1(key), QString::fromLatin1(fallback));
    };
    QVariantMap out{{QStringLiteral("language"), languageCode()},
                    {QStringLiteral("minimize"), on(get("minimize"))},
                    {QStringLiteral("onlineArt"), on(get("onlineArt"))},
                    {QStringLiteral("useSteam"), on(get("useSteam", "1"))},
                    {QStringLiteral("useMenu"), on(get("useMenu", "1"))},
                    {QStringLiteral("defaultRunner"), get("defaultRunner")},
                    {QStringLiteral("prefixRoot"), m_launcher.context().prefixRoot},
                    {QStringLiteral("gamesDir"), m_stores.gamesDir()},
                    {QStringLiteral("autoUpdate"), on(get("autoUpdate"))},
                    {QStringLiteral("arrivals"), on(get("arrivals", "1"))},
                    {QStringLiteral("breakEvery"), get("breakEvery", "0").toInt()},
                    {QStringLiteral("onlineInfo"), on(get("onlineInfo"))},
                    {QStringLiteral("freeAlerts"), on(get("freeAlerts"))},
                    {QStringLiteral("checkVersion"), on(get("checkVersion"))},
                    {QStringLiteral("mergeTwins"), on(get("mergeTwins"))},
                    {QStringLiteral("tray"), on(get("tray"))},
                    {QStringLiteral("nightTheme"), get("nightTheme")},
                    {QStringLiteral("nightFrom"), get("nightFrom", "20:00")},
                    {QStringLiteral("nightTo"), get("nightTo", "07:00")},
                    {QStringLiteral("view"), get("view", "grid")},
                    {QStringLiteral("coverWidth"), get("coverWidth", "168").toInt()}};
    m_pro->addSettings(out);
    return out;
}

void Controller::setSetting(const QString &key, const QVariant &value) {
    const QString text = value.typeId() == QMetaType::Bool ? (value.toBool() ? QStringLiteral("1") : QStringLiteral("0")) : value.toString();
    m_db.setSetting(key, text);
    if (key == u"defaultRunner")
        m_launcher.context().defaultRunnerId = text;
    else if (key == u"prefixRoot" && !text.isEmpty())
        m_launcher.context().prefixRoot = text;
    else if (key == u"mergeTwins") {
        m_filter.setOnce(on(text));
        emit libraryChanged();
    }
    else if (key == u"language") {
        m_language = languageCode();
        emit languageChanged(m_language);
    }
    emit settingsChanged();
    emit currentChanged();
    if (key == u"onlineArt" && on(text)) {
        m_artAsked.clear();
        fetchMissingArt();
    }
    if (key == u"autoUpdate" && on(text))
        m_stores.updateAll();
    if (key == u"useSteam" || key == u"useMenu")
        rescan();
}

QVariantList Controller::languages() const {
    QVariantList out;
    for (const QString &dir : {QStringLiteral(":/i18n"), m_dataDir + QStringLiteral("/i18n")})
        for (const auto &f : QDir(dir).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
            // Qt aggiungerebbe il Paese dove non serve ("American English"), e lo tacerebbe dove serve.
            static const QHash<QString, QString> names{{QStringLiteral("en"), QStringLiteral("English")},
                                                       {QStringLiteral("es"), QStringLiteral("Español")},
                                                       {QStringLiteral("pt"), QStringLiteral("Português (Brasil)")}};
            QString name = names.value(f.completeBaseName(), QLocale(f.completeBaseName()).nativeLanguageName());
            if (!name.isEmpty())
                name[0] = name[0].toUpper();
            out << QVariantMap{{QStringLiteral("code"), f.completeBaseName()}, {QStringLiteral("name"), name}};
        }
    return out;
}

// ---------------------------------------------------------------- partite

void Controller::play(const QString &id) {
    if (const auto g = m_db.game(id))
        playAs(*g);
}

void Controller::playAs(const Game &game) {
    const QString &id = game.id;
    if (m_launcher.isActive(id)) {
        emit message(tr("%1 is already running.").arg(game.title));
        return;
    }
    if (const QString why = m_pro->obstacle(game); !why.isEmpty()) {
        emit message(why);
        return;
    }
    if (game.kind == Kind::Steam && game.availability == Availability::NotInstalled) {
        if (openSteamUrl(game, QStringLiteral("steam://install/") + game.sourceId))
            emit message(tr("Steam is opening to install %1.").arg(game.title));
        return;
    }
    if (isStore(game.source)) {
        if (m_stores.isBusy(id))
            emit message(tr("%1 is still being downloaded or updated.").arg(game.title));
        else if (game.availability == Availability::NotInstalled)
            emit installRequested(id);
        else if (game.availability == Availability::Unavailable)
            start(game); // spiega che il disco non c'è
        else if (m_stores.prepare(game, [this](const Game &ready) { start(ready); }) && game.source != Source::Gog)
            emit message(tr("Starting %1…").arg(game.title)); // il negozio può metterci qualche secondo
        return;
    }
    if (game.kind == Kind::Native && game.source == Source::Manual)
        makeExecutable(game.program); // i file scaricati spesso non hanno il permesso di esecuzione
    start(game);
}

void Controller::start(const Game &game) {
    if (const QString error = m_launcher.launch(game); !error.isEmpty())
        emit failed(game.title, error, QString());
}

void Controller::stop(const QString &id) { m_launcher.stop(id); }

bool Controller::openSteamUrl(const Game &game, const QString &url) {
    const auto &installs = m_launcher.context().steam;
    if (installs.isEmpty()) {
        emit failed(game.title, tr("Steam is not installed."), QString());
        return false;
    }
    QStringList command = installs.first().command;
    for (const auto &s : installs)
        if (s.root == game.program)
            command = s.command;
    command << url;
    const QString program = command.takeFirst();
    return QProcess::startDetached(program, command);
}

void Controller::uninstall(const QString &id, bool withPrefix) {
    const auto g = m_db.game(id);
    if (!g || m_launcher.isActive(id))
        return;
    if (g->kind == Kind::Steam) {
        openSteamUrl(*g, QStringLiteral("steam://uninstall/") + g->sourceId);
        return;
    }
    m_stores.uninstall(id, withPrefix);
}

// Solo un prefix creato da Grafite per questo gioco, e solo nel cestino.
bool Controller::trashPrefix(const Game &game) {
    const auto &context = m_launcher.context();
    const QString prefix = prefixFor(game, context);
    if (game.kind != Kind::Windows || !prefix.startsWith(context.prefixRoot + u'/') || !QFileInfo::exists(prefix) || QFile::moveToTrash(prefix))
        return true;
    emit message(tr("The Windows files could not be moved to the trash: %1").arg(prefix));
    return false;
}

void Controller::openInSteam(const QString &id) {
    if (const auto g = m_db.game(id); g && g->kind == Kind::Steam)
        openSteamUrl(*g, QStringLiteral("steam://nav/games/details/") + g->sourceId);
}

void Controller::onFinished(const QString &id, qint64 seconds, bool transient) {
    if (const auto it = m_installs.constFind(id); it != m_installs.cend()) {
        const Install install = *it;
        m_installs.erase(it);
        QVariantList found;
        for (const auto &p : installedPrograms(install.prefix)) {
            if (install.before.contains(p.path))
                continue;
            QVariantMap c = candidate(p.path, p.title, p.type);
            c[QStringLiteral("prefix")] = install.prefix;
            c[QStringLiteral("runner")] = install.runner;
            c[QStringLiteral("selected")] = found.isEmpty();
            found << c;
        }
        if (found.isEmpty())
            emit failed(install.title, tr("The installer closed without leaving a program to start. If it did install the game, "
                                          "add its .exe from: %1").arg(driveC(install.prefix)), QString());
        else
            emit installerDone(found);
        return;
    }
    if (transient)
        return;
    m_stores.gameClosed();
    changedGame(id);
    emit gameClosed(id, seconds);
    const auto g = m_db.game(id);
    if (g && seconds > 60)
        emit message(tr("%1: played for %2.").arg(g->title, duration(seconds)));
    if (g && g->kind == Kind::Steam)
        m_rescanSoon.start(); // Steam aggiorna le ore dopo la partita
}

// ---------------------------------------------------------------- modifiche

void Controller::update(const QString &id, const QString &field, const QVariant &value) {
    auto g = m_db.game(id);
    if (!g || !change(*g, field, value))
        return;
    m_db.save(*g);
    changedGame(id);
    if (field == u"title" || field == u"hidden")
        m_model.findTwins();
    if (!m_filter.facets().isEmpty()) // con un filtro attivo può non farne più parte
        m_filter.refilter();
}

bool Controller::change(Game &g, const QString &field, const QVariant &value) {
    const QString text = value.toString();
    if (field == u"title") {
        if (text.trimmed().isEmpty() || text.trimmed() == g.title)
            return false;
        g.title = text.trimmed();
        g.titleEdited = true;
    } else if (field == u"favorite") g.favorite = value.toBool();
    else if (field == u"hidden") g.hidden = value.toBool();
    else if (field == u"notes") g.notes = text;
    else if (field == u"status") {
        const auto now = static_cast<Status>(qBound(0, value.toInt(), int(Status::Dropped)));
        if (now == g.status)
            return false;
        g.status = now;
        g.statusAt = QDateTime::currentSecsSinceEpoch();
    }
    else if (field == u"rating") g.rating = qBound(0, value.toInt(), 5);
    else if (field == u"program") {
        g.program = text;
        g.availability = QFileInfo::exists(text) ? Availability::Installed : Availability::Unavailable;
    }
    else if (field == u"arguments") g.arguments = text;
    else if (field == u"workingDir") g.workingDir = text;
    else if (field == u"runner") g.runner = text;
    else if (field == u"prefix") g.prefix = text;
    else if (field == u"environment") g.environment = text;
    else if (field == u"launchOptions") g.launchOptions = text;
    else if (field == u"gamemode") g.gamemode = value.toBool();
    else if (field == u"mangohud") g.mangohud = value.toBool();
    else if (field == u"gamescope") g.gamescope = value.toBool();
    else if (field == u"gamescopeArgs") g.gamescopeArgs = text;
    else if (field == u"terminal") g.terminal = value.toBool();
    else if (field == u"gpu") g.gpu = text;
    else if (field == u"fpsLimit") g.fpsLimit = qBound(0, value.toInt(), 1000);
    else if (field == u"beforeRun") g.beforeRun = text;
    else if (field == u"afterRun") g.afterRun = text;
    else return false;
    return true;
}

void Controller::updateMany(const QStringList &ids, const QString &field, const QVariant &value) {
    static const QStringList common{QStringLiteral("favorite"), QStringLiteral("hidden"), QStringLiteral("status"), QStringLiteral("rating")};
    if (!common.contains(field))
        return;
    m_db.atomically([&] {
        for (const auto &id : ids)
            if (auto g = m_db.game(id); g && change(*g, field, value))
                m_db.save(*g);
    });
    reload();
}

void Controller::collectMany(const QStringList &ids, qint64 collection, bool member) {
    m_db.atomically([&] {
        for (const auto &id : ids)
            m_db.setInCollection(id, collection, member);
    });
    reload();
}

void Controller::removeMany(const QStringList &ids) {
    int removed = 0;
    m_db.atomically([&] {
        for (const auto &id : ids)
            if (const auto g = m_db.game(id); g && !m_launcher.isActive(id) && !m_stores.isBusy(id)) {
                forget(*g);
                ++removed;
            }
    });
    if (ids.contains(m_currentId))
        setCurrentId({});
    reload();
    emit message(tr("%n game(s) removed from the library.", nullptr, removed));
}

void Controller::forget(const Game &g) {
    m_db.remove(g.id, g.source != Source::Manual);
    QFile::remove(QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) + QStringLiteral("/grafite-") +
                  g.id.section(u':', 1) + QStringLiteral(".desktop"));
}

void Controller::remove(const QString &id, bool withPrefix) {
    const auto g = m_db.game(id);
    if (!g || m_launcher.isActive(id) || m_stores.isBusy(id))
        return;
    if (withPrefix)
        trashPrefix(*g);
    forget(*g);
    m_model.remove(id);
    m_model.findTwins();
    if (m_currentId == id)
        setCurrentId({});
    m_stores.refreshUpdates();
    emit libraryChanged();
    emit message(tr("%1 removed from the library.").arg(g->title));
}

bool Controller::createCollection(const QString &name, const QString &withGame) {
    const auto id = m_db.createCollection(name);
    if (!id) {
        if (!name.trimmed().isEmpty())
            emit message(tr("A collection with this name already exists."));
        return false;
    }
    if (!withGame.isEmpty())
        setInCollection(withGame, *id, true);
    emit libraryChanged();
    return true;
}

bool Controller::renameCollection(qint64 id, const QString &name) {
    const bool ok = m_db.renameCollection(id, name);
    if (!ok && !name.trimmed().isEmpty())
        emit message(tr("A collection with this name already exists."));
    emit libraryChanged();
    return ok;
}

void Controller::deleteCollection(qint64 id) {
    m_db.deleteCollection(id);
    if (m_filter.section() == QStringLiteral("collection:") + QString::number(id))
        m_filter.setSection(QStringLiteral("all"));
    m_model.setMemberships(m_db.memberships());
    emit libraryChanged();
    emit currentChanged();
}

void Controller::setInCollection(const QString &id, qint64 collection, bool member) {
    m_db.setInCollection(id, collection, member);
    m_model.setMemberships(m_db.memberships());
    m_filter.refilter();
    emit libraryChanged();
    if (id == m_currentId)
        emit currentChanged();
}

void Controller::createShortcut(const QString &id) {
    const auto g = m_db.game(id);
    if (!g)
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    QDir().mkpath(dir);
    auto escape = [](QString s) { return s.replace(u'\\', QStringLiteral("\\\\")).replace(u'\n', u' '); };
    QFile f(dir + QStringLiteral("/grafite-") + id.section(u':', 1) + QStringLiteral(".desktop"));
    const QString icon = !g->icon.isEmpty() ? g->icon : !g->cover.isEmpty() ? g->cover : QStringLiteral("io.github.grafite");
    const QString text = QStringLiteral("[Desktop Entry]\nType=Application\nName=%1\nExec=\"%2\" run \"%3\"\nIcon=%4\nCategories=Game;\n")
                             .arg(escape(g->title), QCoreApplication::applicationFilePath(), id, escape(icon));
    const bool ok = f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) > 0;
    emit message(ok ? tr("%1 is now in the applications menu.").arg(g->title) : tr("The shortcut could not be created."));
}

// ---------------------------------------------------------------- aggiunta

QVariantMap Controller::candidate(const QString &path, const QString &title, FileType type) const {
    bool known = false;
    for (const auto &g : m_model.games())
        known = known || (g.source == Source::Manual && g.program == path);
    return {{QStringLiteral("path"), path}, {QStringLiteral("title"), title}, {QStringLiteral("type"), int(type)},
            {QStringLiteral("installer"), type == FileType::Windows && looksLikeInstaller(path)},
            {QStringLiteral("known"), known}, {QStringLiteral("selected"), !known},
            {QStringLiteral("prefix"), QString()}, {QStringLiteral("runner"), QString()}};
}

QVariantList Controller::inspect(const QList<QUrl> &urls) {
    QVariantList out;
    int archives = 0, unknown = 0;
    for (const auto &url : urls) {
        const QString path = url.toLocalFile();
        if (QFileInfo(path).isDir()) {
            // Una cartella può essere un gioco solo, oppure una raccolta di giochi.
            const auto direct = programsIn(path, 1);
            auto found = direct.isEmpty() ? scanGameFolder(path) : QList<Candidate>{direct.first()};
            for (const auto &c : found)
                out << candidate(c.path, direct.isEmpty() ? c.title : titleFromPath(path + QStringLiteral("/game")), c.type);
            unknown += found.isEmpty();
            continue;
        }
        const FileType type = detectFile(path);
        if (type == FileType::Archive) ++archives;
        else if (type == FileType::Unknown) ++unknown;
        else out << candidate(QFileInfo(path).absoluteFilePath(), titleFromPath(path), type);
    }
    if (archives)
        emit message(tr("Extract the archive first, then add the folder it contains."));
    else if (unknown && out.isEmpty())
        emit message(tr("No game found there. Choose a program, an AppImage, an .exe or a ROM."));
    return out;
}

QVariantList Controller::chooseFiles() {
    const auto files = QFileDialog::getOpenFileUrls(nullptr, tr("Choose the game's file"), QUrl::fromLocalFile(m_home));
    return files.isEmpty() ? QVariantList() : inspect(files);
}

QVariantList Controller::chooseFolder() {
    const QString dir = QFileDialog::getExistingDirectory(nullptr, tr("Choose the folder with your games"), m_home);
    if (dir.isEmpty())
        return {};
    QVariantList out;
    for (const auto &c : scanGameFolder(dir))
        out << candidate(c.path, c.title, c.type);
    if (out.isEmpty())
        emit message(tr("No game found there. Choose a program, an AppImage, an .exe or a ROM."));
    return out;
}

void Controller::add(const QVariantList &candidates) {
    QString last;
    int added = 0;
    for (const auto &value : candidates) {
        const auto c = value.toMap();
        if (!c.value(QStringLiteral("selected")).toBool())
            continue;
        auto g = gameFromFile(c.value(QStringLiteral("path")).toString());
        if (!g)
            continue;
        if (const QString title = c.value(QStringLiteral("title")).toString().trimmed(); !title.isEmpty())
            g->title = title;
        g->prefix = c.value(QStringLiteral("prefix")).toString();
        g->runner = c.value(QStringLiteral("runner")).toString();
        if (g->kind == Kind::Windows)
            g->icon = m_artwork.store(windowsProgramIcon(g->program), g->id + QStringLiteral("-icon"));
        if (m_db.save(*g)) {
            last = g->id;
            ++added;
        }
    }
    if (!added)
        return;
    reload();
    if (added == 1)
        setCurrentId(last);
    emit message(tr("%n game(s) added.", nullptr, added));
    fetchMissingArt();
}

void Controller::chooseInstaller() {
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("Choose the installer"), m_home,
                                                      tr("Windows installers") + QStringLiteral(" (*.exe *.msi *.EXE *.MSI)"));
    if (!path.isEmpty())
        runInstaller(path);
}

bool Controller::runInstaller(const QString &path) {
    auto g = gameFromFile(path);
    if (!g || g->kind != Kind::Windows)
        return false;
    const auto &context = m_launcher.context();
    const Runner *runner = runnerFor(*g, context);
    Install install;
    install.title = g->title;
    install.prefix = prefixFor(*g, context);
    install.runner = runner ? runner->id : QString();
    g->prefix = install.prefix;
    const QString key = installKey(g->sourceId);
    const QString error = m_launcher.launchTransient(*g, key);
    if (!error.isEmpty()) {
        emit failed(g->title, error, QString());
        return false;
    }
    m_installs.insert(key, install);
    emit message(tr("Follow the installer. When it closes, Grafite looks for the game."));
    return true;
}

void Controller::prefixTool(const QString &id, const QString &tool) {
    auto g = m_db.game(id);
    if (!g || g->kind != Kind::Windows)
        return;
    const auto &context = m_launcher.context();
    g->prefix = prefixFor(*g, context);
    g->arguments.clear();
    g->launchOptions.clear();
    g->gamemode = g->mangohud = g->gamescope = false;
    if (tool == u"winecfg" || tool == u"regedit") {
        g->program = tool;
    } else if (tool == u"winetricks") {
        const Runner *runner = runnerFor(*g, context);
        const bool proton = runner && runner->type == Runner::Type::Proton;
        if (proton && !context.tools.umu.isEmpty()) {
            g->program = QStringLiteral("winetricks");
        } else {
            g->kind = Kind::Native;
            g->program = context.tools.winetricks;
            g->environment = QStringLiteral("WINEPREFIX=") + (proton ? g->prefix + QStringLiteral("/pfx") : g->prefix);
        }
    } else {
        const QString file = QFileDialog::getOpenFileName(nullptr, tr("Choose a Windows program"), g->installDir,
                                                          tr("Windows programs") + QStringLiteral(" (*.exe *.msi *.bat *.EXE *.MSI)"));
        if (file.isEmpty())
            return;
        g->program = file;
    }
    g->title = QStringLiteral("%1 (%2)").arg(QFileInfo(g->program).fileName(), g->title);
    const QString error = m_launcher.launchTransient(*g, QStringLiteral("tool:") + id);
    if (!error.isEmpty())
        emit failed(g->title, error, QString());
}

void Controller::openPath(const QString &path) {
    if (!QFileInfo::exists(path)) {
        emit message(tr("This folder does not exist yet."));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

QString Controller::chooseFile(const QString &title, const QString &current) {
    return QFileDialog::getOpenFileName(nullptr, title, current.isEmpty() ? m_home : current);
}

QString Controller::chooseDir(const QString &title, const QString &current) {
    return QFileDialog::getExistingDirectory(nullptr, title, current.isEmpty() ? m_home : current);
}

QString Controller::log(const QString &id) const {
    QFile f(m_launcher.logPath(id));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    constexpr qint64 limit = 200 * 1024; // certi giochi scrivono centinaia di MB
    if (f.size() > limit)
        f.seek(f.size() - limit);
    return QString::fromUtf8(f.readAll());
}

QVariantList Controller::sessions(const QString &id) {
    QVariantList out;
    for (const auto &s : m_db.sessionsOf(id, 10))
        if (!s.open)
            out << QVariantMap{{QStringLiteral("when"), when(s.startedAt)}, {QStringLiteral("length"), duration(qMax<qint64>(1, s.lastSeen - s.startedAt))}};
    return out;
}

// ---------------------------------------------------------------- copertine

void Controller::searchArt(const QString &title) {
    const int request = ++m_artRequest;
    m_artBusy = true;
    m_art.clear();
    emit artChanged();
    m_artwork.search(title, [this, request](const QList<ArtMatch> &matches, const QString &error) {
        if (request != m_artRequest)
            return; // è partita un'altra ricerca
        m_artBusy = false;
        for (const auto &m : matches)
            m_art << QVariantMap{{QStringLiteral("name"), m.name}, {QStringLiteral("cover"), m.coverUrl}, {QStringLiteral("hero"), m.heroUrl}};
        emit artChanged();
        if (!error.isEmpty())
            emit message(tr("The search failed: %1").arg(error));
    });
}

void Controller::saveArt(const QString &id, const QString &cover, const QString &hero, bool edited) {
    auto g = m_db.game(id);
    if (!g || (g->artEdited && !edited))
        return;
    if (!cover.isEmpty()) g->cover = cover;
    if (!hero.isEmpty()) g->hero = hero;
    g->artEdited = g->artEdited || edited;
    m_db.save(*g);
    changedGame(id);
}

void Controller::fetchArt(const QString &id, const QString &coverUrl, const QString &heroUrl, bool edited) {
    if (!coverUrl.isEmpty())
        m_artwork.download(coverUrl, id + QStringLiteral("-cover"), [=, this](const QString &path) { saveArt(id, path, {}, edited); });
    if (!heroUrl.isEmpty())
        m_artwork.download(heroUrl, id + QStringLiteral("-hero"), [=, this](const QString &path) { saveArt(id, {}, path, edited); });
}

void Controller::applyArt(const QString &id, const QString &coverUrl, const QString &heroUrl) { fetchArt(id, coverUrl, heroUrl, true); }

void Controller::chooseArt(const QString &id, const QString &field) {
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("Choose a picture"), {},
                                                      tr("Pictures") + QStringLiteral(" (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (path.isEmpty())
        return;
    const QString copy = m_artwork.adopt(path, id + u'-' + field);
    if (copy.isEmpty())
        emit message(tr("This picture cannot be read."));
    else
        saveArt(id, field == u"cover" ? copy : QString(), field == u"hero" ? copy : QString(), true);
}

void Controller::resetArt(const QString &id) {
    auto g = m_db.game(id);
    if (!g)
        return;
    g->artEdited = false;
    g->cover.clear();
    g->hero.clear();
    if (g->kind == Kind::Steam)
        applySteamArtwork(g->program, *g);
    m_db.save(*g);
    changedGame(id);
    m_artAsked.remove(id);
    fetchMissingArt();
}

void Controller::searchMissingArt(const Game &game) {
    // Si accetta solo un titolo identico: meglio nessuna copertina di una sbagliata.
    const QString id = game.id, wanted = searchKey(game.title).remove(u' ');
    m_artwork.search(game.title, [this, id, wanted](const QList<ArtMatch> &matches, const QString &error) {
        if (!error.isEmpty())
            m_artAsked.remove(id); // senza rete si riprova alla prossima scansione
        for (const auto &m : matches)
            if (searchKey(m.name).remove(u' ') == wanted)
                return fetchArt(id, m.coverUrl, m.heroUrl, false);
    });
}

void Controller::fetchMissingArt() {
    const bool online = on(m_db.setting(QStringLiteral("onlineArt")));
    QStringList steamIds;
    for (const auto &g : m_model.games()) {
        if (!g.cover.isEmpty() || g.artEdited || g.hidden || m_artAsked.contains(g.id))
            continue;
        if (isStore(g.source)) {
            // Le copertine vengono dal negozio in cui si è entrati: nessun altro ne sa niente.
            m_artAsked << g.id;
            m_stores.client().art(g, [this, g, online](const QString &cover, const QString &hero) {
                if (!cover.isEmpty())
                    fetchArt(g.id, cover, hero, false);
                else if (online)
                    searchMissingArt(g);
            });
        } else if (online) {
            m_artAsked << g.id;
            g.kind == Kind::Steam ? void(steamIds << g.sourceId) : searchMissingArt(g);
        }
    }
    for (qsizetype i = 0; i < steamIds.size(); i += 40)
        m_artwork.forApps(steamIds.mid(i, 40), [this](const QList<ArtMatch> &matches, const QString &) {
            for (const auto &m : matches)
                fetchArt(steamGameId(m.appId), m.coverUrl, m.heroUrl, false);
        });
}

// ---------------------------------------------------------------- testi

QString Controller::duration(qint64 seconds) const {
    if (seconds < 60)
        return seconds > 0 ? tr("less than a minute") : tr("never");
    if (seconds < 3600)
        return tr("%n min", nullptr, int(seconds / 60));
    const double hours = double(seconds) / 3600;
    const bool whole = hours >= 10 || qRound(hours * 10) % 10 == 0; // «1 h», non «1,0 h»
    return tr("%1 h").arg(QLocale(m_language).toString(hours, 'f', whole ? 0 : 1));
}

QString Controller::when(qint64 t) const {
    if (t <= 0)
        return tr("never");
    const QDate day = QDateTime::fromSecsSinceEpoch(t).date(), today = QDate::currentDate();
    const qint64 days = day.daysTo(today);
    if (days <= 0) return tr("today");
    if (days == 1) return tr("yesterday");
    if (days < 7) return tr("%n day(s) ago", nullptr, int(days));
    return QLocale(m_language).toString(day, QLocale::ShortFormat);
}

QString Controller::size(qint64 bytes) const {
    return bytes > 0 ? QLocale(m_language).formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat) : QStringLiteral("–");
}

QString Controller::sourceName(int source) const {
    switch (static_cast<Source>(source)) {
    case Source::Steam: return QStringLiteral("Steam");
    case Source::Menu: return tr("Applications menu");
    case Source::Manual: return tr("Added by you");
    default: return storeInfo(static_cast<Source>(source)).name;
    }
}

QString Controller::imageSource(const QString &kind, const QString &file, const QString &icon, const QString &title, int radius,
                                bool grey, const QColor &paper, const QColor &ink) const {
    auto enc = [](const QString &s) { return QString::fromLatin1(QUrl::toPercentEncoding(s)); };
    return QStringLiteral("image://art/%1?file=%2&icon=%3&title=%4&radius=%5&grey=%6&paper=%7&ink=%8")
        .arg(kind, enc(file), enc(icon), enc(title), QString::number(radius), grey ? QStringLiteral("1") : QStringLiteral("0"),
             enc(paper.name()), enc(ink.name()));
}

} // namespace grafite
