// Prova i negozi con programmi finti (tests/fake_store.py) e un GOG finto: nessun account e nessuna rete.
#include "core/database.h"
#include "core/downloads.h"
#include "core/launcher.h"
#include "core/processes.h"
#include "core/shellwords.h"
#include "fake_gog.h"

#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

using namespace grafite;

namespace {

void write(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    f.write(data);
}
QByteArray read(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Una casa finta con i tre programmi finti e la cartella dei giochi.
struct Rig {
    QTemporaryDir tmp;
    FakeGog gog;
    QString home = tmp.filePath("home"), games = home + "/Games", bin = tmp.filePath("bin"), dir = tmp.filePath("stores");
    std::unique_ptr<StoreClient> client;
    std::unique_ptr<Downloads> downloads;

    Rig() {
        QDir().mkpath(games);
        QDir().mkpath(bin);
        for (const char *name : {"legendary", "gogdl", "nile"}) {
            QFile::copy(QStringLiteral(SOURCE_DIR "/tests/fake_store.py"), bin + '/' + name);
            QFile::setPermissions(bin + '/' + name, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        }
        open();
    }
    void open() {
        downloads.reset();
        client = std::make_unique<StoreClient>(dir);
        client->setTool(Source::Epic, bin + "/legendary");
        client->setTool(Source::Gog, bin + "/gogdl");
        client->setTool(Source::Amazon, bin + "/nile");
        client->setGogServer(gog.url());
        downloads = std::make_unique<Downloads>(*client, tmp.filePath("logs"), home);
    }
    void publishUpdate() {
        write(bin + "/new-version", "x");
        gog.update = true;
    }
    QByteArray calls() const { return read(bin + "/calls"); }

    QString signIn(Source s) {
        QString error = "nessuna risposta", page;
        client->openSignIn(s, [&](const QUrl &url, const QString &e) {
            page = url.toString();
            if (!e.isEmpty()) error = e;
            else client->signIn(s, s == Source::Epic ? QString(32, 'a') : s == Source::Gog ? QString(45, 'g') : "AMZNCODE12345678", [&](const QString &e) { error = e; });
        });
        [&] { QTRY_VERIFY_WITH_TIMEOUT(error != "nessuna risposta", 10000); }();
        return error;
    }
    QList<Game> sync(Source s) {
        QList<Game> out;
        bool done = false;
        client->sync(s, [&](const QList<Game> &games, const QString &error) {
            out = games;
            done = true;
            if (!error.isEmpty()) qWarning() << error;
        });
        [&] { QTRY_VERIFY_WITH_TIMEOUT(done, 10000); }();
        return out;
    }
    Game game(Source s, const QString &sourceId) {
        for (const auto &g : sync(s))
            if (g.sourceId == sourceId) return g;
        return {};
    }
    Downloads::Job job(const Game &g, Downloads::Action action = Downloads::Action::Install) {
        Downloads::Job j;
        j.gameId = g.id; j.sourceId = g.sourceId; j.title = g.title; j.source = g.source; j.action = action;
        j.path = action == Downloads::Action::Install ? freeFolder(games, g.title, g.id) : g.installDir;
        j.native = g.kind == Kind::Native; j.language = "it-IT"; j.version = g.latest; j.bytes = 900;
        return j;
    }
    // Aggiunge un lavoro e ne aspetta la fine. Torna l'errore, o una stringa vuota.
    QString work(const Downloads::Job &j) {
        QSignalSpy ok(downloads.get(), &Downloads::finished);
        QString error;
        const auto c = QObject::connect(downloads.get(), &Downloads::failed, [&](const Downloads::Job &f) { error = f.error; });
        if (!downloads->find(j.gameId)) downloads->add(j);
        else downloads->resume(j.gameId);
        [&] { QTRY_VERIFY_WITH_TIMEOUT(ok.size() || !error.isEmpty(), 15000); }();
        QObject::disconnect(c);
        return error;
    }
    QStringList remove(const Game &g) {
        QSignalSpy spy(downloads.get(), &Downloads::uninstalled);
        downloads->uninstall(g);
        [&] { QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 15000); }();
        return spy.isEmpty() ? QStringList{"mai"} : QStringList{spy[0][1].toString(), spy[0][2].toString()};
    }
};

} // namespace

class StoreTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { qRegisterMetaType<Downloads::Job>(); }

    void signInCodes_data() {
        QTest::addColumn<int>("source");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("strict");
        QTest::addColumn<QString>("loose");
        const QString epic(32, 'a'), gog(45, 'g');
        const int e = int(Source::Epic), g = int(Source::Gog), a = int(Source::Amazon);
        QTest::newRow("epic page") << e << "{\"redirectUrl\":\"https://localhost/launcher/authorized?code=" + epic + "\",\"authorizationCode\":\"" + epic + "\",\"sid\":null}" << epic << epic;
        QTest::newRow("epic not signed in") << e << "{\"redirectUrl\":\"https://epicgames.com\",\"authorizationCode\":null}" << "" << "";
        QTest::newRow("epic bare") << e << " \"" + epic + "\"\n" << "" << epic;
        QTest::newRow("epic rubbish") << e << "una frase qualunque" << "" << "";
        QTest::newRow("gog address") << g << "https://embed.gog.com/on_login_success?origin=client&code=" + gog << gog << gog;
        QTest::newRow("gog bare") << g << gog << "" << gog;
        QTest::newRow("gog other site") << g << "https://example.com/?code=" + gog << "" << gog;
        QTest::newRow("amazon address") << a << "https://www.amazon.com/?openid.assoc_handle=x&openid.oa2.authorization_code=ANabc123DEF456ghi&x=1" << "ANabc123DEF456ghi" << "ANabc123DEF456ghi";
        QTest::newRow("amazon home") << a << "https://www.amazon.com/" << "" << "";
    }
    void signInCodes() {
        QFETCH(int, source);
        QFETCH(QString, text);
        QFETCH(QString, strict);
        QFETCH(QString, loose);
        QCOMPARE(signInCode(Source(source), text, true), strict);
        QCOMPARE(signInCode(Source(source), text, false), loose);
    }
    void readsProgressOfEveryTool() {
        Progress p;
        QVERIFY(readProgress("[DLManager] INFO: = Progress: 12.34% (5/40), Running for 00:00:10, ETA: 01:02:03", p));
        QCOMPARE(p.percent, 12.34);
        QCOMPARE(p.secondsLeft, 3723);
        QVERIFY(readProgress("[PROGRESS] INFO: = Progress: 101.50 5/4, Running for: 00:00:10, ETA: 00:00:03", p));
        QCOMPARE(p.percent, 100.0);
        QVERIFY(readProgress("INFO [PROGRESS]:\t  + Download\t- 1.50 MiB/s", p));
        QCOMPARE(p.bytesPerSecond, 1.5 * 1024 * 1024);
        QVERIFY(!readProgress("[DLManager] INFO:  + Disk\t- 9.00 MiB/s (write)", p));
        QVERIFY(!readProgress("qualcosa", p));
    }
    void brokenAnswersAreHarmless() {
        for (const QByteArray &junk : {QByteArray(), QByteArray("null"), QByteArray("<html>"), QByteArray("[1,2,{}]"), QByteArray("{\"products\":3}")}) {
            QVERIFY(parseEpicLibrary(junk).isEmpty());
            QVERIFY(parseAmazonLibrary(junk).isEmpty());
            QCOMPARE(parseGogPage(junk).pages, 0);
            QVERIFY(parseGogBuild(junk).isEmpty());
            QVERIFY(parseLicences(junk).size() <= 3);
            QCOMPARE(parsePlan(Source::Gog, junk, "en-US").diskBytes, 0);
            QVERIFY(!withLaunchReply(Source::Epic, {}, junk));
            QVERIFY(!withLaunchReply(Source::Amazon, {}, junk));
        }
        QCOMPARE(closestLanguage({"de-DE", "it-IT", "en-US"}, "it"), QString("it-IT"));
        QCOMPARE(closestLanguage({"de-DE", "en-US"}, "it"), QString("en-US"));
        QCOMPARE(closestLanguage({"de-DE"}, "it"), QString("de-DE"));
        QCOMPARE(closestLanguage({}, "it"), QString());
    }
    void secretsStayOutOfMessages() {
        const QString clean = StoreClient::withoutSecrets("GET https://cdn.epic.com/a/b?f_token=abc&x=1 failed, bearer " + QString(60, 'k'));
        QVERIFY(clean.contains("https://cdn.epic.com/a/b"));
        QVERIFY(!clean.contains("f_token") && !clean.contains("kkkk"));
    }
    void onlyItsOwnFoldersAreDeleted() {
        QTemporaryDir tmp;
        const QString home = tmp.filePath("home"), base = home + "/Games";
        QDir().mkpath(base);
        QCOMPARE(folderName("Baldur's Gate: \"II\" / x", "id"), QString("Baldur's Gate II x"));
        QCOMPARE(folderName("../..", "gog:1"), QString("gog_1"));
        QCOMPARE(folderName(".hidden.", "id"), QString("hidden"));

        write(base + "/Gioco/salvataggio", "mio"); // c'era già
        const QString path = freeFolder(base, "Gioco", "gog:1");
        QCOMPARE(path, base + "/Gioco (2)");
        QVERIFY(!removeOwnedFolder(base + "/Gioco", "gog:1", home));
        QVERIFY(markFolder(path, "gog:1"));
        QCOMPARE(freeFolder(base, "Gioco", "gog:1"), path); // la riusa per riprendere
        QCOMPARE(freeFolder(base, "Gioco", "gog:2"), base + "/Gioco (3)");
        write(path + "/sub/.nascosto", "x");
        QVERIFY(QFile::link(base + "/Gioco", path + "/collegamento"));
        QVERIFY(!removeOwnedFolder(path, "gog:2", home)); // di un altro gioco
        QVERIFY(QFile::link(path, base + "/scorciatoia"));
        QVERIFY(!removeOwnedFolder(base + "/scorciatoia", "gog:1", home));
        QVERIFY(removeOwnedFolder(path, "gog:1", home));
        QVERIFY(!QFileInfo::exists(path));
        QCOMPARE(read(base + "/Gioco/salvataggio"), QByteArray("mio")); // il collegamento non è stato seguito

        QVERIFY(markFolder(home, "gog:1")); // un segno finito per sbaglio nella home o sopra
        QVERIFY(markFolder(tmp.path(), "gog:1"));
        QVERIFY(!removeOwnedFolder(home, "gog:1", home));
        QVERIFY(!removeOwnedFolder(tmp.path(), "gog:1", home));
        QVERIFY(!removeOwnedFolder("Games", "gog:1", home));
        QVERIFY(QFileInfo::exists(base + "/Gioco/salvataggio"));
    }
    void oldLibrariesAreKept() {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("library.db");
        {
            Database db(path);
            Game g;
            g.id = "manual:x"; g.title = "Vecchio"; g.notes = "nota"; g.playSeconds = 99;
            db.save(g);
            db.finishSession(db.startSession(g.id, "m", 1000), 1060, true);
        }
        {
            // Riporta il file a com'era con la prima versione di Grafite.
            auto raw = QSqlDatabase::addDatabase("QSQLITE", "raw");
            raw.setDatabaseName(path);
            QVERIFY(raw.open());
            QSqlQuery q(raw);
            for (const char *sql : {"DROP TABLE profiles", "DROP TABLE diary", "DROP TABLE shots", "ALTER TABLE games DROP COLUMN gpu", "ALTER TABLE games DROP COLUMN fps_limit", "ALTER TABLE games DROP COLUMN before_run", "ALTER TABLE games DROP COLUMN after_run", "ALTER TABLE games DROP COLUMN status", "ALTER TABLE games DROP COLUMN status_at", "ALTER TABLE games DROP COLUMN rating", "ALTER TABLE games DROP COLUMN info", "ALTER TABLE collections DROP COLUMN rules", "ALTER TABLE games DROP COLUMN version", "ALTER TABLE games DROP COLUMN latest", "ALTER TABLE games DROP COLUMN store", "PRAGMA user_version = 1"})
                QVERIFY(q.exec(sql));
        }
        QSqlDatabase::removeDatabase("raw");
        Database db(path);
        QVERIFY2(db.isOpen(), qPrintable(db.lastError()));
        auto g = db.game("manual:x");
        QVERIFY(g && g->notes == "nota" && g->playSeconds == 159 && g->version.isEmpty() && g->store.isEmpty());
        QCOMPARE(db.sessionsOf("manual:x", 5).size(), 1);
        g->store["a"] = "è";
        g->version = "1";
        db.save(*g);
        QCOMPARE(db.game("manual:x")->store["a"].toString(), QString("è"));
    }
    void signingOutKeepsWhatMatters() {
        Database db(":memory:");
        auto game = [](const char *id) {
            Game g;
            g.id = QString("gog:") + id; g.sourceId = id; g.source = Source::Gog; g.title = id;
            g.availability = Availability::NotInstalled;
            return g;
        };
        Game installed = game("1"), played = game("2"), plain = game("3");
        installed.availability = Availability::Installed;
        installed.version = "1"; installed.latest = "2"; installed.installDir = "/x";
        db.mergeScan(Source::Gog, {installed, played, plain});
        played.playSeconds = 5;
        db.save(played);
        QVERIFY(db.game("gog:1")->updatable());
        Game offline = installed;
        offline.latest.clear();
        db.mergeScan(Source::Gog, {offline, played, plain});
        QVERIFY(db.game("gog:1")->updatable()); // il negozio non ha risposto: resta ciò che si sapeva
        db.forgetStore(Source::Gog);
        QVERIFY(db.game("gog:1") && db.game("gog:2") && !db.game("gog:3"));
        Game gone = game("1");
        db.mergeScan(Source::Gog, {gone});
        const auto after = db.game("gog:1");
        QVERIFY(after->availability == Availability::NotInstalled && after->installDir.isEmpty() && !after->updatable());
    }

    void toolsMustMatchTheirFingerprint() {
        QTemporaryDir tmp;
        for (const Source s : kStores)
            for (const char *cpu : {"x86_64", "arm64"}) {
                const auto t = storeTool(s, cpu);
                QVERIFY(t && t->sha256.size() == 64 && t->url.scheme() == "https" && t->url.host() == "github.com" && t->bytes > 0);
            }
        QVERIFY(!storeTool(Source::Epic, "riscv64"));
    }
    void signsInAndOut_data() {
        QTest::addColumn<int>("source");
        QTest::addColumn<int>("games");
        QTest::newRow("epic") << int(Source::Epic) << 6;
        QTest::newRow("gog") << int(Source::Gog) << 5;
        QTest::newRow("amazon") << int(Source::Amazon) << 3;
    }
    void signsInAndOut() {
        QFETCH(int, source);
        QFETCH(int, games);
        const Source s = Source(source);
        Rig rig;
        QVERIFY(!rig.client->account(s).signedIn);
        QVERIFY(!rig.client->sync(s, [](const QList<Game> &, const QString &) {}));
        QString error;
        rig.client->signIn(s, "sbagliato", [&](const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QVERIFY(!rig.client->account(s).signedIn);
        QCOMPARE(rig.signIn(s), QString());
        QCOMPARE(rig.client->account(s).name, QString("Prova"));
        QCOMPARE(rig.sync(s).size(), games);
        QVERIFY(rig.client->account(s).syncedAt > 0);
        rig.open(); // alla riapertura è ancora dentro
        QVERIFY(rig.client->account(s).signedIn);
        bool out = false;
        rig.client->signOut(s, [&](const QString &e) { out = e.isEmpty(); });
        QTRY_VERIFY(out);
        QVERIFY(!rig.client->account(s).signedIn);
        // Nessuna credenziale resta sul disco.
        QDirIterator it(rig.dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QByteArray data = read(it.next());
            QVERIFY2(!data.contains("segreto") && !data.contains("gog-token"), qPrintable(it.filePath()));
        }
    }
    void readsTheLibraries() {
        Rig rig;
        for (const Source s : kStores)
            QCOMPARE(rig.signIn(s), QString());
        const Game good = rig.game(Source::Epic, "Good"), ea = rig.game(Source::Epic, "Ea");
        QCOMPARE(good.id, QString("epic:Good"));
        QVERIFY(good.availability == Availability::NotInstalled && good.kind == Kind::Windows && good.latest == "1.0");
        QVERIFY(good.store["cover"].toString().startsWith("https://img.example.com/t.jpg?"));
        QCOMPARE(ea.store["blocked"].toString(), QString("The EA App"));
        const Game native = rig.game(Source::Gog, "5");
        QCOMPARE(native.kind, Kind::Native);
        QCOMPARE(rig.game(Source::Gog, "1").kind, Kind::Windows);
        QString cover;
        rig.client->art(native, [&](const QString &c, const QString &) { cover = c; });
        QTRY_COMPARE(cover, QString("https://images.gog.com/abc_glx_vertical_cover.jpg?namespace=gamesdb"));
        rig.gog.expired = true;
        QString error;
        rig.client->sync(Source::Gog, [&](const QList<Game> &, const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QVERIFY(error.contains("Sign in again"));
        QVERIFY(!rig.gog.asked.contains("/login")); // il token non segue i rimandi
    }
    void plansBeforeInstalling() {
        Rig rig;
        for (const Source s : kStores)
            QCOMPARE(rig.signIn(s), QString());
        InstallPlan plan;
        bool done = false;
        auto ask = [&](const Game &g, bool native, const QString &lang) {
            done = false;
            rig.client->plan(g, native, lang, [&](const InstallPlan &p) { plan = p; done = true; });
            QTRY_VERIFY(done);
        };
        const Game epic = rig.game(Source::Epic, "Good");
        ask(epic, false, "it");
        QVERIFY(plan.diskBytes == 5000 && plan.downloadBytes == 3000 && plan.dlcs == QStringList{"Costumi"});
        QCOMPARE(plan.licences.size(), 1);
        QVERIFY(!QFileInfo::exists(rig.dir + "/epic/agreed")); // mostrare una licenza non vuol dire accettarla
        QString error = "?";
        rig.client->acceptLicences(epic, [&](const QString &e) { error = e; });
        QTRY_COMPARE(error, QString());
        ask(epic, false, "it");
        QVERIFY(plan.licences.isEmpty());
        ask(rig.game(Source::Gog, "1"), false, "it");
        QVERIFY(plan.language == "it-IT" && plan.version == "100" && plan.diskBytes == 2020 && plan.dlcDiskBytes == 6);
        ask(rig.game(Source::Gog, "5"), true, "it");
        QVERIFY(plan.language == "en-US" && plan.version == "1.5" && plan.diskBytes == 900);
        ask(rig.game(Source::Amazon, "amzn1.good"), false, "it");
        QCOMPARE(plan.downloadBytes, 900);
    }

    void fullLife_data() {
        QTest::addColumn<int>("source");
        QTest::addColumn<QString>("id");
        QTest::newRow("epic") << int(Source::Epic) << "Good";
        QTest::newRow("gog windows") << int(Source::Gog) << "1";
        QTest::newRow("gog linux") << int(Source::Gog) << "5";
        QTest::newRow("amazon") << int(Source::Amazon) << "amzn1.good";
    }
    // Installa, avvia, aggiorna, controlla e disinstalla.
    void fullLife() {
        QFETCH(int, source);
        QFETCH(QString, id);
        const Source s = Source(source);
        Rig rig;
        QCOMPARE(rig.signIn(s), QString());
        auto job = rig.job(rig.game(s, id));
        if (s == Source::Gog) job.version = job.native ? "1.5" : "100";
        QSignalSpy progress(rig.downloads.get(), &Downloads::progressed);
        QCOMPARE(rig.work(job), QString());
        QVERIFY(progress.size() > 3);
        QVERIFY(rig.downloads->jobs().isEmpty());
        Game g = rig.game(s, id);
        QCOMPARE(g.availability, Availability::Installed);
        QVERIFY(!g.updatable());
        QCOMPARE(g.installDir, job.path);
        QVERIFY(ownsFolder(g.installDir, g.id));
        QVERIFY2(QFileInfo::exists(g.program), qPrintable(g.program)); // anche con le maiuscole sbagliate

        Game ready;
        QString error = "?";
        g.environment = "FROM_STORE=2";
        g.arguments = "-mio";
        rig.client->prepare(g, [&](const Game &r, const QString &e) { ready = r; error = e; });
        QTRY_COMPARE(error, QString());
        QVERIFY(splitWords(ready.arguments).endsWith("-mio"));
        QVERIFY(QFileInfo::exists(ready.program));
        if (s == Source::Epic) {
            QCOMPARE(splitWords(ready.arguments), QStringList({"-skip intro", "-AUTH_PASSWORD=segretissimo", "-epicusername=Nome Cognome", "-mio"}));
            LaunchContext context;
            context.runners = {{"wine", "Wine", Runner::Type::Wine, "/usr/bin/wine"}};
            context.prefixRoot = rig.tmp.path();
            const auto spec = buildLaunch(ready, context);
            QCOMPARE(spec.environment.last(), (std::pair<QString, QString>{"FROM_STORE", "2"})); // decide l'utente
            QVERIFY(!buildLaunch(g, context).arguments.join(' ').contains("segretissimo")); // la riga mostrata non ha segreti
            write(rig.bin + "/offline", "x");
            error = "?";
            rig.client->prepare(g, [&](const Game &, const QString &e) { error = e; });
            QTRY_COMPARE(error, QString()); // senza rete parte lo stesso
            QFile::remove(rig.bin + "/offline");
        } else if (id == "1") {
            QCOMPARE(splitWords(ready.arguments), QStringList({"-conf", "..\\a b.conf", "-mio"}));
        } else if (id == "5") {
            Database db(":memory:");
            db.save(g);
            Launcher launcher(db, rig.tmp.filePath("logs"));
            launcher.setPollInterval(100);
            QSignalSpy finished(&launcher, &Launcher::finished);
            QCOMPARE(launcher.launch(ready), QString());
            QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 8000);
            QCOMPARE(read(g.installDir + "/started").trimmed(), QByteArray("-mio"));
        }

        rig.publishUpdate();
        g = rig.game(s, id);
        QVERIFY(g.updatable());
        job = rig.job(g, Downloads::Action::Update);
        QCOMPARE(rig.work(job), QString());
        g = rig.game(s, id);
        QVERIFY(!g.updatable() && g.availability == Availability::Installed);
        QCOMPARE(rig.work(rig.job(g, Downloads::Action::Repair)), QString());

        write(g.installDir + "/mio salvataggio", "importante");
        const auto result = rig.remove(g);
        QCOMPARE(result[0], QString());
        QCOMPARE(rig.game(s, id).availability, Availability::NotInstalled);
        if (s == Source::Gog) {
            QVERIFY(!QFileInfo::exists(g.installDir));
        } else { // legendary e nile tolgono solo i file del gioco: Grafite dice dove sono gli altri
            QCOMPARE(result[1], g.installDir);
            QVERIFY(QFileInfo::exists(g.installDir + "/mio salvataggio"));
        }
        // E si può installare di nuovo.
        job = rig.job(rig.game(s, id));
        QCOMPARE(rig.work(job), QString());
        QVERIFY(QFileInfo::exists(rig.game(s, id).program));
    }

    void failures_data() {
        QTest::addColumn<int>("source");
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("says");
        QTest::addColumn<bool>("retry");
        QTest::newRow("epic stops half way") << int(Source::Epic) << "Dies" << "https://cdn.example.com/f" << true;
        QTest::newRow("epic lies") << int(Source::Epic) << "Liar" << "" << true;
        QTest::newRow("epic full") << int(Source::Epic) << "Full" << "not enough space" << false;
        QTest::newRow("gog stops half way") << int(Source::Gog) << "3" << "" << true;
        QTest::newRow("gog full") << int(Source::Gog) << "4" << "not enough space" << false;
    }
    // Tutti questi casi escono con 0 o quasi in silenzio: Grafite non deve crederci.
    void failures() {
        QFETCH(int, source);
        QFETCH(QString, id);
        QFETCH(QString, says);
        QFETCH(bool, retry);
        Rig rig;
        QCOMPARE(rig.signIn(Source(source)), QString());
        const auto job = rig.job(rig.game(Source(source), id));
        const QString error = rig.work(job);
        QVERIFY2(!error.isEmpty() && error.contains(says), qPrintable(error));
        QVERIFY(!error.contains("SECRET"));
        QCOMPARE(rig.downloads->find(job.gameId)->state, Downloads::State::Failed);
        QVERIFY(!read(rig.tmp.filePath("logs/download_" + QString(job.gameId).replace(':', '_') + ".log")).contains("SECRET"));
        if (retry && id != "Liar") {
            QCOMPARE(rig.work(job), QString()); // riprende da dov'era
            QCOMPARE(rig.game(Source(source), id).availability, Availability::Installed);
        } else {
            QSignalSpy cancelled(rig.downloads.get(), &Downloads::cancelled);
            rig.downloads->cancel(job.gameId);
            QTRY_COMPARE(cancelled.size(), 1);
            QVERIFY(!QFileInfo::exists(job.path));
        }
    }
    void missingFilesAreFetchedAgain() {
        Rig rig;
        QCOMPARE(rig.signIn(Source::Amazon), QString());
        const auto job = rig.job(rig.game(Source::Amazon, "amzn1.holes"));
        QCOMPARE(rig.work(job), QString());
        QVERIFY(rig.calls().contains("nile verify amzn1.holes --path " + job.path.toUtf8()));
        for (int i = 0; i < 7; ++i)
            QVERIFY(QFileInfo::exists(job.path + "/f" + QString::number(i)));
        const QByteArray raw = read(rig.dir + "/amazon/nile/manifests/amzn1.holes.raw");
        const auto files = parseAmazonManifest(raw);
        QVERIFY(files.size() == 9 && files.value("Dati/f7") == 100);
        InstalledGame game;
        game.sourceId = "amzn1.holes";
        game.path = job.path;
        QVERIFY(amazonFilesComplete(game, rig.dir));
        write(job.path + "/f3", "corto");
        write(job.path + "/salvataggio", QByteArray(5000, 'x')); // i file in più non nascondono quelli rovinati
        QVERIFY(!amazonFilesComplete(game, rig.dir));
        for (qsizetype cut = 0; cut < raw.size(); ++cut) // un elenco troncato non vale mai
            QVERIFY(parseAmazonManifest(raw.first(cut)).isEmpty());
        for (qsizetype at = 0; at < raw.size(); ++at) { // e uno rovinato non fa danni
            QByteArray bad = raw;
            bad[at] = char(bad[at] ^ 0x55);
            parseAmazonManifest(bad);
        }
    }

    void pausesAndResumes_data() {
        QTest::addColumn<int>("source");
        QTest::addColumn<QString>("id");
        QTest::newRow("epic") << int(Source::Epic) << "Slow";
        QTest::newRow("gog") << int(Source::Gog) << "2";
        QTest::newRow("amazon") << int(Source::Amazon) << "amzn1.slow";
    }
    void pausesAndResumes() {
        QFETCH(int, source);
        QFETCH(QString, id);
        const Source s = Source(source);
        Rig rig;
        QCOMPARE(rig.signIn(s), QString());
        const auto job = rig.job(rig.game(s, id));
        auto percent = [&] { const auto *j = rig.downloads->find(job.gameId); return j ? j->progress.percent : -1; };
        auto state = [&] { const auto *j = rig.downloads->find(job.gameId); return j ? j->state : Downloads::State::Queued; };
        rig.downloads->add(job);
        QVERIFY(!rig.downloads->add(job)); // non due volte
        QTRY_VERIFY(percent() > 15);
        const QString marker = rig.downloads->find(job.gameId)->marker;
        QVERIFY(!processesWithMarker(marker).isEmpty());
        rig.downloads->pause(job.gameId);
        QTRY_COMPARE(state(), Downloads::State::Paused);
        QVERIFY(processesWithMarker(marker).isEmpty());
        QCOMPARE(rig.game(s, id).availability, Availability::NotInstalled);

        // Chiudere durante il download: alla riapertura riprende da solo e non ricomincia.
        rig.downloads->resume(job.gameId);
        QTRY_VERIFY(percent() > 40);
        const auto calls = rig.calls().count(" " + id.toUtf8());
        rig.open();
        QVERIFY(rig.downloads->jobs().isEmpty());
        QSignalSpy done(rig.downloads.get(), &Downloads::finished);
        rig.downloads->restore();
        QVERIFY(percent() > 40);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 8000);
        QVERIFY(rig.calls().count(" " + id.toUtf8()) > calls);
        QCOMPARE(rig.game(s, id).availability, Availability::Installed);
    }
    void aPausedDownloadStaysPaused() {
        Rig rig;
        QCOMPARE(rig.signIn(Source::Gog), QString());
        const auto job = rig.job(rig.game(Source::Gog, "2"));
        rig.downloads->add(job);
        QTRY_VERIFY(rig.downloads->find(job.gameId)->progress.percent > 15);
        rig.downloads->pause(job.gameId);
        rig.open(); // chiuso mentre si stava fermando
        rig.downloads->restore();
        QCOMPARE(rig.downloads->find(job.gameId)->state, Downloads::State::Paused);
        QVERIFY(!rig.downloads->running());
    }
    // Download a orario: fuori dalle ore scelte la coda aspetta, poi riprende da dove era.
    void heldDownloadsWaitAndContinue() {
        Rig rig;
        QCOMPARE(rig.signIn(Source::Epic), QString());
        const auto job = rig.job(rig.game(Source::Epic, "Slow"));
        rig.downloads->setHeld(true);
        rig.downloads->add(job);
        QTest::qWait(150);
        QVERIFY(!rig.downloads->running() && rig.downloads->find(job.gameId)->state == Downloads::State::Queued);
        rig.downloads->setHeld(false);
        QTRY_VERIFY(rig.downloads->find(job.gameId)->progress.percent > 15);
        rig.downloads->setHeld(true);
        QTRY_VERIFY(!rig.downloads->running());
        QCOMPARE(rig.downloads->find(job.gameId)->state, Downloads::State::Queued); // in coda, non in pausa
        QSignalSpy done(rig.downloads.get(), &Downloads::finished);
        QTest::qWait(150);
        QVERIFY(done.isEmpty());
        rig.downloads->setHeld(false);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 8000);
        QCOMPARE(rig.game(Source::Epic, "Slow").availability, Availability::Installed);
    }
    void cancellingCleansUp() {
        Rig rig;
        QCOMPARE(rig.signIn(Source::Epic), QString());
        const auto job = rig.job(rig.game(Source::Epic, "Slow"));
        write(rig.games + "/altro/file", "resta");
        rig.downloads->add(job);
        QTRY_VERIFY(rig.downloads->find(job.gameId)->progress.percent > 15);
        QSignalSpy cancelled(rig.downloads.get(), &Downloads::cancelled);
        rig.downloads->pause(job.gameId);
        rig.downloads->cancel(job.gameId); // ripensarci subito dopo la pausa
        QTRY_COMPARE_WITH_TIMEOUT(cancelled.size(), 1, 8000);
        QVERIFY(!QFileInfo::exists(job.path) && !QFileInfo::exists(rig.dir + "/epic/tmp/Slow.resume"));
        QVERIFY(QFileInfo::exists(rig.games + "/altro/file"));
        QVERIFY(rig.downloads->jobs().isEmpty());
    }
    void uninstallsDuringAnotherDownload() {
        Rig rig;
        QCOMPARE(rig.signIn(Source::Epic), QString());
        QCOMPARE(rig.work(rig.job(rig.game(Source::Epic, "Good"))), QString());
        const Game good = rig.game(Source::Epic, "Good");
        const auto slow = rig.job(rig.game(Source::Epic, "Slow"));
        QSignalSpy done(rig.downloads.get(), &Downloads::finished);
        rig.downloads->add(slow);
        QTRY_VERIFY(rig.downloads->find(slow.gameId)->progress.percent > 15);
        QCOMPARE(rig.remove(good), QStringList({"", ""})); // il download si fa da parte...
        QCOMPARE(rig.game(Source::Epic, "Good").availability, Availability::NotInstalled);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 10000); // ...e poi finisce
        QCOMPARE(rig.game(Source::Epic, "Slow").availability, Availability::Installed);
    }
    void unpluggedDisks() {
        Rig rig;
        for (const Source s : kStores)
            QCOMPARE(rig.signIn(s), QString());
        QCOMPARE(rig.work(rig.job(rig.game(Source::Epic, "Good"))), QString());
        QCOMPARE(rig.work(rig.job(rig.game(Source::Gog, "1"))), QString());
        QVERIFY(QDir().rename(rig.games, rig.games + "-altrove"));
        for (const auto &[s, id] : {std::pair{Source::Epic, "Good"}, std::pair{Source::Gog, "1"}}) {
            const Game g = rig.game(s, id);
            QCOMPARE(g.availability, Availability::Unavailable);
            QVERIFY(!g.updatable());
            QVERIFY(rig.work(rig.job(g, Downloads::Action::Update)).contains(g.installDir));
            QVERIFY(!QFileInfo::exists(rig.games)); // non si ricrea la cartella al posto del disco
            rig.downloads->cancel(g.id);
            QCOMPARE(rig.remove(g), QStringList({"", ""})); // si può comunque dimenticare
            QCOMPARE(rig.game(s, id).availability, Availability::NotInstalled);
        }
        QVERIFY(QFileInfo::exists(rig.games + "-altrove/Epic Good/Bin/Game.exe")); // i file sul disco restano
        QVERIFY(!rig.work(rig.job(rig.game(Source::Amazon, "amzn1.good"))).isEmpty());
        QVERIFY(!QFileInfo::exists(rig.games));
    }
    void missingToolIsExplained() {
        Rig rig;
        rig.client->setTool(Source::Epic, "/non/esiste/legendary");
        write(rig.dir + "/epic/user.json", "{\"displayName\":\"x\"}");
        rig.open();
        rig.client->setTool(Source::Epic, "/non/esiste/legendary");
        QString error;
        rig.client->sync(Source::Epic, [&](const QList<Game> &, const QString &e) { error = e; });
        QTRY_VERIFY(error.contains("/non/esiste/legendary"));
        Game g;
        g.id = "epic:Good"; g.sourceId = "Good"; g.source = Source::Epic; g.title = "G";
        QVERIFY(rig.work(rig.job(g)).contains("/non/esiste/legendary"));
    }

    // Risposte vere dei tre programmi, raccolte senza nessun accesso.
    void explains_data() {
        QTest::addColumn<QString>("log");
        QTest::addColumn<QString>("expected");
        QTest::newRow("guasto interno") << "INFO [CLI]:\t Searching for x\nTraceback (most recent call last):\n  File \"cli.py\", line 232, in handle_launch\n"
                                           "TypeError: 'NoneType' object is not iterable\n[PYI-176924:ERROR] Failed to execute script 'cli' due to unhandled exception!\n"
                                        << "Amazon Games did not answer as expected.";
        QTest::newRow("guasto di rete") << "Traceback (most recent call last):\n  File \"x.py\"\nrequests.exceptions.ConnectionError: Max retries exceeded\n"
                                        << "Amazon Games cannot be reached. Check your connection.";
        QTest::newRow("messaggio") << "[cli] ERROR: Game x is not currently installed!\n" << "Amazon Games answered: Game x is not currently installed!";
    }
    void explains() {
        QFETCH(QString, log);
        QTemporaryDir dir;
        StoreClient client(dir.path());
        StoreClient::Reply r;
        r.started = true;
        r.code = 1;
        r.log = log;
        QTEST(client.explain(Source::Amazon, r), "expected");
    }

    void planNeedsAnAccount() {
        QTemporaryDir dir;
        StoreClient client(dir.path());
        for (const Source source : kStores) {
            Game g;
            g.id = g.sourceId = "1";
            g.source = source;
            QString error;
            client.plan(g, false, "it", [&](const InstallPlan &p) { error = p.error; });
            QTRY_COMPARE(error, QString("%1 is not connected. Connect it to install its games.").arg(storeInfo(source).name));
        }
    }
};

QTEST_GUILESS_MAIN(StoreTests)
#include "store_tests.moc"
