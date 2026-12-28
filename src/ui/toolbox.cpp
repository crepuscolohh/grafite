#include "ui/toolbox.h"

#include "core/background.h"
#include "core/peicon.h"

#include <QCollator>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>
#include <QSysInfo>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;

Toolbox::Toolbox(Controller &app, QObject *parent) : QObject(parent), m_app(app), m_db(app.database()) {
    // Un download interrotto da una chiusura improvvisa.
    for (const auto &f : QDir(app.runnersDir()).entryInfoList({u"*.scaricamento"_s, u".nuovo-*"_s}, QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot))
        f.isDir() ? QDir(f.filePath()).removeRecursively() : QFile::remove(f.filePath());
    // In coda: prima si caricano le traduzioni nuove, poi si riscrivono i testi già composti.
    connect(&app, &Controller::languageChanged, this, [this] {
        if (!m_disks.isEmpty())
            describeStorage();
        emit protonsChanged();
    }, Qt::QueuedConnection);
}

Toolbox::~Toolbox() = default;

// ---------------------------------------------------------------- Proton

QVariantList Toolbox::protons() const {
    QVariantList out;
    for (const auto &r : m_own) {
        int used = 0;
        for (const auto &g : m_app.library().games())
            used += g.runner == u"proton:"_s + r.path;
        out << QVariantMap{{u"name"_s, r.name}, {u"size"_s, m_app.size(r.bytes)}, {u"used"_s, used}};
    }
    return out;
}

QVariantList Toolbox::releases() const {
    QVariantList out;
    for (const auto &r : m_releases) {
        const bool have = std::any_of(m_own.begin(), m_own.end(), [&](const OwnRunner &o) { return o.name == r.name; });
        out << QVariantMap{{u"name"_s, r.name}, {u"size"_s, m_app.size(r.bytes)}, {u"when"_s, m_app.when(QDate::fromString(r.date, Qt::ISODate).startOfDay().toSecsSinceEpoch())}, {u"have"_s, have}};
    }
    return out;
}

void Toolbox::refreshProtons() {
    inBackground(this, [dir = m_app.runnersDir()] { return ownRunners(dir); }, [this](const QList<OwnRunner> &found) {
        m_own = found;
        emit protonsChanged();
    });
}

void Toolbox::loadReleases() {
    if (m_reading)
        return;
    m_reading = true;
    m_releasesError.clear();
    emit protonsChanged();
    m_fetcher.get(runnerReleasesUrl(), [this](const QByteArray &body, const QString &error) {
        m_reading = false;
        m_releasesError = error;
        if (error.isEmpty())
            m_releases = parseRunnerReleases(body, QSysInfo::currentCpuArchitecture());
        emit protonsChanged();
    });
}

void Toolbox::setJob(const QString &name, double percent, const QString &text) {
    m_job = name.isEmpty() ? QVariantMap() : QVariantMap{{u"name"_s, name}, {u"percent"_s, percent}, {u"text"_s, text}};
    emit jobChanged();
}

void Toolbox::download(const QString &name) {
    const auto it = std::find_if(m_releases.begin(), m_releases.end(), [&](const RunnerRelease &r) { return r.name == name; });
    if (it == m_releases.end() || !m_job.isEmpty())
        return;
    const RunnerRelease release = *it;
    const QString dir = m_app.runnersDir(), archive = dir + u'/' + name + u".scaricamento"_s;
    QDir().mkpath(dir);
    // Per un momento ci sono insieme l'archivio e il suo contenuto, che è circa il triplo.
    if (const qint64 free = QStorageInfo(dir).bytesAvailable(); free >= 0 && free < release.bytes * 4) {
        emit m_app.failed(name, tr("There is not enough space: about %1 are needed, and %2 are free.").arg(m_app.size(release.bytes * 4), m_app.size(free)), QString());
        return;
    }
    setJob(name, 0, tr("Downloading…"));
    auto fetch = [=, this](const QByteArray &hash) {
        m_fetcher.download(release.url, archive, [=, this](qint64 done, qint64 total) {
            const qint64 all = total > 0 ? total : release.bytes;
            setJob(name, all > 0 ? 100.0 * double(done) / double(all) : -1, tr("%1 of %2").arg(m_app.size(done), m_app.size(all)));
        }, [=, this](const QString &error) {
            if (error.isEmpty())
                return adopt(release, archive, hash);
            const bool stopped = m_job.value(u"stopped"_s).toBool();
            setJob({}, 0, {});
            if (!stopped)
                emit m_app.failed(name, tr("The download failed: %1").arg(error), QString());
        });
    };
    if (!release.sha256.isEmpty())
        return fetch(release.sha256);
    m_fetcher.get(release.sums, [=, this](const QByteArray &body, const QString &error) {
        const QByteArray hash = body.simplified().split(' ').value(0);
        if (error.isEmpty() && hash.size() == 128)
            return fetch(hash);
        setJob({}, 0, {});
        emit m_app.failed(name, tr("Its checksum could not be read, so it was not downloaded."), QString());
    });
}

void Toolbox::adopt(const RunnerRelease &release, const QString &archive, const QByteArray &hash) {
    const QString name = release.name;
    setJob(name, -1, tr("Checking and unpacking…"));
    inBackground(this, [archive, hash, dir = m_app.runnersDir(), name] { return adoptRunner(archive, hash, dir, name); }, [this, name](const QString &error) {
        setJob({}, 0, {});
        if (!error.isEmpty()) {
            emit m_app.failed(name, error == u"checksum" ? tr("The file is not the one that was published: it was damaged on the way, or changed. It was deleted.")
                                                         : tr("It could not be unpacked: %1").arg(error), QString());
            return;
        }
        refreshProtons();
        m_app.rescan(); // così compare fra le scelte
        emit m_app.message(tr("%1 is ready. Choose it in the settings, or in the Launch tab of a game.").arg(name));
    });
}

void Toolbox::cancelDownload() {
    if (m_job.isEmpty() || m_job.value(u"percent"_s).toDouble() < 0)
        return;
    m_job[u"stopped"_s] = true;
    m_fetcher.cancel();
}

void Toolbox::removeProton(const QString &name) {
    const auto &context = m_app.launcher().context();
    const QString path = QFileInfo(m_app.runnersDir() + u'/' + name).canonicalFilePath(), id = u"proton:"_s + path;
    for (const auto &a : m_app.launcher().active())
        if (const Runner *r = a.game.kind == Kind::Windows ? runnerFor(a.game, context) : nullptr; r && r->path == path) {
            emit m_app.message(tr("%1 is using it. Close the game first.").arg(a.game.title));
            return;
        }
    inBackground(this, [dir = m_app.runnersDir(), name] { return removeRunner(dir, name); }, [this, id, name](bool ok) {
        if (!ok) {
            emit m_app.message(tr("%1 could not be deleted.").arg(name));
            return;
        }
        for (const auto &g : m_db.games()) // chi l'aveva scelta torna a quella predefinita
            if (g.runner == id)
                m_app.update(g.id, u"runner"_s, QString());
        if (m_db.setting(u"defaultRunner"_s) == id)
            m_app.setSetting(u"defaultRunner"_s, QString());
        refreshProtons();
        m_app.rescan();
        if (!m_storage.isEmpty())
            measure();
        emit m_app.message(tr("%1 deleted.").arg(name));
    });
}

// ---------------------------------------------------------------- componenti

QVariantList Toolbox::components(const QString &gameId) const {
    QSet<QString> have;
    if (const auto g = m_db.game(gameId)) {
        const QString prefix = QFileInfo(driveC(prefixFor(*g, m_app.launcher().context()))).path();
        QFile log(prefix + u"/winetricks.log"_s);
        if (log.open(QIODevice::ReadOnly))
            for (const auto &line : log.readAll().split('\n'))
                have << QString::fromUtf8(line.trimmed());
    }
    const std::pair<const char *, QString> known[] = {
        {"vcrun2022", tr("Visual C++ 2015–2022. Many games need it to open.")},
        {"d3dx9", tr("DirectX 9 libraries, for games from before 2011.")},
        {"d3dcompiler_47", tr("Shader compiler, for black screens and missing pictures.")},
        {"dotnet48", tr(".NET Framework 4.8, for games with their own launcher. It takes several minutes.")},
        {"xact", tr("DirectX sound, for games without audio.")},
        {"physx", tr("PhysX, for games that ask for it when they open.")},
        {"quartz", tr("DirectShow, for videos that do not play.")},
        {"corefonts", tr("Microsoft fonts, for missing or strange text.")},
    };
    QVariantList out;
    for (const auto &[id, about] : known)
        out << QVariantMap{{u"id"_s, QString::fromLatin1(id)}, {u"about"_s, about}, {u"have"_s, have.contains(QString::fromLatin1(id))}};
    return out;
}

// ---------------------------------------------------------------- altri launcher

void Toolbox::lookElsewhere() {
    if (m_searching)
        return;
    m_searching = true;
    emit foreignChanged();
    QStringList roots;
    for (const auto &s : m_app.launcher().context().steam)
        roots << s.root;
    inBackground(this, [home = m_app.home(), roots] { return findForeignLibraries(home, roots); }, [this](const QList<ForeignLibrary> &found) {
        m_searching = false;
        m_foreign.clear();
        m_found.clear();
        for (const auto &library : found) {
            QVariantList games;
            for (const auto &g : library.games) {
                bool known = false;
                for (const auto &mine : m_app.library().games())
                    known = known || mine.program == g.program || (isStore(mine.source) && !mine.installDir.isEmpty() && g.program.startsWith(mine.installDir + u'/'));
                m_found.insert(g.id, g);
                games << QVariantMap{{u"id"_s, g.id}, {u"title"_s, g.title}, {u"path"_s, g.program}, {u"known"_s, known}, {u"played"_s, g.playSeconds > 0 ? m_app.duration(g.playSeconds) : QString()}};
            }
            m_foreign << QVariantMap{{u"name"_s, library.name}, {u"games"_s, games}, {u"left"_s, library.left}};
        }
        emit foreignChanged();
    });
}

void Toolbox::bringIn(const QStringList &ids) {
    QList<Game> games;
    for (const auto &id : ids)
        if (m_found.contains(id))
            games << m_found.take(id);
    if (games.isEmpty())
        return;
    for (auto &g : games) {
        g.addedAt = QDateTime::currentSecsSinceEpoch();
        if (g.kind == Kind::Windows)
            g.icon = m_app.artwork().store(windowsProgramIcon(g.program), g.id + u"-icon"_s);
    }
    m_db.atomically([&] {
        for (const auto &g : games)
            m_db.save(g);
    });
    m_foreign.clear();
    emit foreignChanged();
    m_app.refresh();
    m_app.fetchMissingArt();
    emit m_app.message(tr("%n game(s) added. Nothing changed in the other launcher.", nullptr, int(games.size())));
}

// ---------------------------------------------------------------- spazio

QSet<QString> Toolbox::prefixesInUse() const {
    QSet<QString> out;
    const auto &context = m_app.launcher().context();
    for (const auto &g : m_app.library().games()) {
        out << prefixFor(g, context); // di tutti: un gioco può essere stato di Windows e tornarci
        if (!g.prefix.isEmpty())
            out << QDir::cleanPath(g.prefix);
    }
    for (const auto &a : m_app.launcher().active()) // un installer ancora aperto
        out << prefixFor(a.game, context);
    return out;
}

void Toolbox::measure() {
    if (m_measuring)
        return;
    m_measuring = true;
    emit storageChanged();
    struct Result {
        QList<Disk> disks;
        QList<Leftover> leftovers;
        QHash<QString, qint64> sizes;
    };
    const QString root = m_app.launcher().context().prefixRoot, home = m_app.home();
    QStringList places{home, m_app.stores().gamesDir(), root};
    QHash<QString, QString> manual; // giochi aggiunti a mano, di cui nessuno dice quanto occupano
    QHash<QString, int> shared;
    for (const auto &g : m_app.library().games()) {
        if (g.availability != Availability::Installed)
            continue;
        if (g.source != Source::Menu && !g.installDir.isEmpty())
            places << g.installDir;
        if (g.source == Source::Manual) {
            manual.insert(g.id, g.program);
            ++shared[QFileInfo(g.program).path()];
        }
    }
    places.removeDuplicates();
    inBackground(this, [=, wanted = prefixesInUse()] {
        Result r{disksOf(places), findLeftovers(root, wanted), {}};
        for (auto it = manual.cbegin(); it != manual.cend(); ++it) {
            const QFileInfo f(it.value());
            const QString dir = f.path(), suffix = f.suffix().toLower();
            // Tutta la cartella solo se è chiaramente del gioco: non la Home, non Scaricati, non una con più giochi.
            const bool whole = shared.value(dir) == 1 && suffix != u"appimage" && detectFile(f.filePath()) != FileType::Rom && dir.startsWith(home + u'/') &&
                               dir.mid(home.size() + 1).contains(u'/');
            r.sizes.insert(it.key(), whole ? folderBytes(dir) : f.size());
        }
        return r;
    }, [this](const Result &r) {
        m_measuring = false;
        m_db.atomically([&] {
            for (auto it = r.sizes.cbegin(); it != r.sizes.cend(); ++it)
                if (auto g = m_db.game(it.key()); g && g->sizeBytes != it.value()) {
                    g->sizeBytes = it.value();
                    m_db.save(*g);
                }
        });
        m_app.refresh();
        m_disks = r.disks;
        m_leftovers = r.leftovers;
        describeStorage();
    });
    refreshProtons();
}

void Toolbox::describeStorage() {
    QVariantList disks, games, leftovers;
    for (const auto &d : m_disks)
        disks << QVariantMap{{u"name"_s, d.name.isEmpty() ? tr("System disk") : d.name}, {u"path"_s, d.path}, {u"percent"_s, 100.0 * double(d.total - d.free) / double(d.total)},
                             {u"free"_s, m_app.size(d.free)}, {u"total"_s, m_app.size(d.total)}};
    QList<Game> big;
    qint64 sum = 0;
    for (const auto &g : m_app.library().games())
        if (g.availability == Availability::Installed && g.sizeBytes > 0) {
            big << g;
            sum += g.sizeBytes;
        }
    std::sort(big.begin(), big.end(), [](const Game &a, const Game &b) { return a.sizeBytes > b.sizeBytes; });
    for (const auto &g : big.mid(0, 20))
        games << QVariantMap{{u"id"_s, g.id}, {u"title"_s, g.title}, {u"cover"_s, g.cover}, {u"icon"_s, g.icon}, {u"size"_s, m_app.size(g.sizeBytes)},
                             {u"percent"_s, 100.0 * double(g.sizeBytes) / double(big.first().sizeBytes)},
                             {u"last"_s, g.lastPlayed ? tr("Last played %1").arg(m_app.when(g.lastPlayed)) : tr("Not played yet")}};
    qint64 wasted = 0;
    for (const auto &l : m_leftovers) {
        wasted += l.bytes;
        leftovers << QVariantMap{{u"name"_s, l.name}, {u"path"_s, l.path}, {u"size"_s, m_app.size(l.bytes)}, {u"when"_s, m_app.when(l.changed)}};
    }
    m_storage = {{u"disks"_s, disks}, {u"games"_s, games}, {u"sum"_s, m_app.size(sum)}, {u"leftovers"_s, leftovers}, {u"wasted"_s, m_app.size(wasted)}};
    emit storageChanged();
}

void Toolbox::trashLeftover(const QString &path) {
    // Si ricontrolla adesso: nel frattempo potrebbe servire a un gioco appena aggiunto.
    const QString root = m_app.launcher().context().prefixRoot;
    const auto wanted = prefixesInUse();
    const bool ours = QFileInfo(path).path() == QDir::cleanPath(root) && !QFileInfo(path).isSymLink() &&
                      (QFileInfo::exists(path + u"/drive_c"_s) || QFileInfo::exists(path + u"/pfx/drive_c"_s));
    if (!ours || std::any_of(wanted.begin(), wanted.end(), [&](const QString &w) { return w == path || w.startsWith(path + u'/'); }))
        return measure();
    emit m_app.message(QFile::moveToTrash(path) ? tr("Moved to the trash.") : tr("The Windows files could not be moved to the trash: %1").arg(path));
    measure();
}

} // namespace grafite
