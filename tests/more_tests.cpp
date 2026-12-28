// Le funzioni aggiunte con la 0.5.0, senza interfaccia. Le risposte dei siti hanno la forma di quelle vere, con giochi inventati.
#include "core/achievements.h"
#include "core/artwork.h"
#include "core/catalogue.h"
#include "core/database.h"
#include "core/fetcher.h"
#include "core/launcher.h"
#include "core/otherlaunchers.h"
#include "core/protons.h"
#include "core/storage.h"
#include "core/transfer.h"
#include "fake_web.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QProcess>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using namespace grafite;

static void put(const QString &path, const QByteArray &text = "x", bool exec = false) {
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    f.write(text);
    f.close();
    if (exec) f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}
static QByteArray get(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(manca)");
}
static qint64 at(const char *iso) { return QDateTime::fromString(QString::fromLatin1(iso), Qt::ISODate).toSecsSinceEpoch(); }

// Il formato binario di Steam, scritto quanto basta.
static QByteArray vdfText(const char *key, const QByteArray &value) { return QByteArray(1, 1) + key + '\0' + value + '\0'; }
static QByteArray vdfInt(const char *key, qint32 value) {
    QByteArray n(4, '\0');
    qToLittleEndian(value, n.data());
    return QByteArray(1, 2) + key + '\0' + n;
}
static QByteArray vdfObject(const char *key, const QByteArray &inside) { return QByteArray(1, 0) + key + '\0' + inside + '\x08'; }
static QByteArray winProgram() { return QByteArray("MZ") + QByteArray(200, '\0'); }

// Fuori dalla classe: moc si perde con queste stringhe.
static const char kGame1[] = R"({"77":{"success":true,"data":{"type":"game","name":"Faro","short_description":"Un faro &amp; il mare.<br>Fine&#33;","developers":["Casa Uno","Casa Due"],"publishers":["Casa Uno"],
            "genres":[{"id":"25","description":"Avventura"},{"id":"9999","description":"Boh"}],"release_date":{"coming_soon":false,"date":"3 mar 2021"},"metacritic":{"score":81,"url":"x"},"controller_support":"full"}}})";
static const char kGame2[] = R"({"77":{"success":false}})";
static const char kGame3[] = R"({"tier":"gold","total":12})";
static const char kGame4[] = R"({"tier":"<b>"})";
static const char kGame5[] = R"({"appnews":{"newsitems":[{"title":"Novità","url":"https://esempio.it/a b","date":100},{"title":"Trappola","url":"file:///etc/passwd","date":5}]}})";
static const char kProtons1[] =
    R"([{"tag_name":"GE-Proton99-2","published_at":"2030-01-02T00:00:00Z","assets":[)"
    R"({"name":"GE-Proton99-2-aarch64.tar.gz","size":5,"browser_download_url":"https://g.it/arm","digest":"sha256:aa"},)"
    R"({"name":"GE-Proton99-2-x86_64.sha512sum","size":1,"browser_download_url":"https://g.it/sum"},)"
    R"({"name":"GE-Proton99-2-x86_64.tar.gz","size":7,"browser_download_url":"https://g.it/x86","digest":"sha256:BB"}]},)"
    R"({"tag_name":"GE-Proton98-1","published_at":"2029-01-02T00:00:00Z","assets":[)"
    R"({"name":"GE-Proton98-1.tar.gz","size":3,"browser_download_url":"https://g.it/old"},{"name":"GE-Proton98-1.sha512sum","size":1,"browser_download_url":"https://g.it/oldsum"}]},)"
    R"({"tag_name":"../fuori","assets":[{"name":"a.tar.gz","size":3,"browser_download_url":"https://g.it/a","digest":"sha256:cc"}]},)"
    R"({"tag_name":"Senza-impronta","assets":[{"name":"a.tar.gz","size":3,"browser_download_url":"https://g.it/a"}]}])";

class MoreTests : public QObject {
    Q_OBJECT
    QString env(const LaunchSpec &s, const char *name) {
        QString out;
        for (const auto &[k, v] : s.environment) if (k == QLatin1String(name)) out = v;
        return out;
    }

private slots:
    void initTestCase() { QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy); }

    // ------------------------------------------------ dati
    void oldLibraryGainsTheNewColumns() {
        QTemporaryDir tmp;
        const QString file = tmp.filePath("library.db");
        {
            Database db(file);
            Game g;
            g.id = "manual:a";
            g.title = "Faro";
            g.notes = "la chiave";
            g.playSeconds = 7200;
            db.save(g);
        }
        { // com'era con la 0.4: senza le colonne nuove
            auto raw = QSqlDatabase::addDatabase("QSQLITE", "vecchio");
            raw.setDatabaseName(file);
            QVERIFY(raw.open());
            QSqlQuery q(raw);
            for (const char *c : {"gpu", "fps_limit", "before_run", "after_run", "status", "status_at", "rating", "info"})
                QVERIFY(q.exec(QString("ALTER TABLE games DROP COLUMN %1").arg(c)));
            QVERIFY(q.exec("PRAGMA user_version = 3"));
            raw.close();
        }
        QSqlDatabase::removeDatabase("vecchio");
        Database db(file);
        QVERIFY(db.isOpen());
        auto g = *db.game("manual:a");
        QCOMPARE(g.notes, "la chiave");
        QCOMPARE(g.playSeconds, 7200);
        QCOMPARE(g.status, Status::None);
        g.status = Status::Finished;
        g.statusAt = 99;
        g.rating = 4;
        g.fpsLimit = 60;
        g.gpu = "pci-0000_01_00_0";
        g.beforeRun = "echo prima";
        g.afterRun = "echo dopo";
        g.info = {{"appId", "42"}, {"genres", QJsonArray{"3"}}};
        QVERIFY(db.save(g));
        const auto back = *db.game("manual:a");
        QVERIFY(back.status == Status::Finished && back.statusAt == 99 && back.rating == 4 && back.fpsLimit == 60 && back.gpu == g.gpu);
        QVERIFY(back.beforeRun == "echo prima" && back.afterRun == "echo dopo" && back.info == g.info);
    }
    void statusSurvivesRemovedStoreAndMove() {
        Database db(":memory:");
        Game g;
        g.id = "epic:Uno";
        g.source = Source::Epic;
        g.sourceId = "Uno";
        g.title = "Uno";
        g.availability = Availability::NotInstalled;
        db.save(g);
        g.id = "epic:Due";
        g.sourceId = "Due";
        g.status = Status::Backlog;
        db.save(g);
        db.forgetStore(Source::Epic); // chi ha uno stato non è «mai toccato»
        QCOMPARE(db.games().size(), 1);
        QCOMPARE(db.games().first().id, "epic:Due");
        // In un trasloco vince lo stato più recente, e il voto che c'è.
        const QJsonObject old{{"games", QJsonArray{QJsonObject{{"id", "epic:Due"}, {"source", 3}, {"kind", 1}, {"sourceId", "Due"}, {"title", "Due"}, {"status", 3}, {"statusAt", 500}, {"rating", 5}}}}};
        transfer::merge(db, old, {"/d", "/h", "/s"}, [](const QJsonObject &r) { return r; });
        QCOMPARE(db.game("epic:Due")->status, Status::Finished);
        QCOMPARE(db.game("epic:Due")->rating, 5);
    }

    // ------------------------------------------------ avvio
    void frameLimitAndGraphicsCard() {
        LaunchContext c;
        c.runners = {{"wine", "Wine", Runner::Type::Wine, "/usr/bin/wine"}};
        c.prefixRoot = "/p";
        c.gpus = {{"pci-0000_01_00_0", "NVIDIA Uno", true}, {"pci-0000_00_02_0", "Intel Due", false}};
        c.tools.mangohud = "/usr/bin/mangohud";
        c.tools.gamescope = "/usr/bin/gamescope";
        Game g;
        g.kind = Kind::Windows;
        g.program = "/g/a.exe";
        QVERIFY(env(buildLaunch(g, c), "DXVK_FRAME_RATE").isEmpty() && env(buildLaunch(g, c), "DRI_PRIME").isEmpty());
        g.fpsLimit = 60;
        g.gpu = "pci-0000_01_00_0";
        auto s = buildLaunch(g, c);
        QCOMPARE(env(s, "DXVK_FRAME_RATE"), "60");
        QCOMPARE(env(s, "VKD3D_FRAME_RATE"), "60");
        QCOMPARE(env(s, "__NV_PRIME_RENDER_OFFLOAD"), "1");
        QVERIFY(env(s, "MANGOHUD_CONFIG").isEmpty());
        g.gpu = "pci-0000_00_02_0";
        g.mangohud = true;
        g.gamescope = true;
        g.gamescopeArgs = "-f";
        s = buildLaunch(g, c);
        QCOMPARE(env(s, "DRI_PRIME"), "pci-0000_00_02_0");
        QVERIFY(env(s, "MANGOHUD_CONFIG").contains("fps_limit=60"));
        QCOMPARE(s.arguments.mid(0, 4), QStringList({"-f", "-r", "60", "--"}));
        g.gamescopeArgs = "-r 144"; // ciò che è scritto a mano ha la precedenza
        QCOMPARE(buildLaunch(g, c).arguments.count("-r"), 1);
        g.gpu = "pci-9999"; // una scheda che non c'è più
        QVERIFY(env(buildLaunch(g, c), "DRI_PRIME").isEmpty());
        g.environment = "DXVK_FRAME_RATE=30";
        QCOMPARE(env(buildLaunch(g, c), "DXVK_FRAME_RATE"), "30");
    }
    void commandsBeforeAndAfter() {
        QTemporaryDir tmp;
        const QString log = tmp.filePath("log");
        put(tmp.filePath("gioco.sh"), "#!/bin/sh\necho \"gioco $1\" >> '" + log.toUtf8() + "'\nexit 3\n", true);
        Game g;
        g.program = tmp.filePath("gioco.sh");
        g.arguments = "\"due parole\"";
        QCOMPARE(buildLaunch(g, {}).program, g.program); // senza comandi non cambia niente
        g.beforeRun = "echo prima >> '" + log + "'";
        g.afterRun = "echo \"dopo\" >> '" + log + "'";
        const auto s = buildLaunch(g, {});
        QCOMPARE(QProcess::execute(s.program, s.arguments), 3); // l'esito resta quello del gioco
        QCOMPARE(get(log), "prima\ngioco due parole\ndopo\n");
        // Anche fermando il gioco, il comando finale parte.
        QFile::remove(log);
        put(tmp.filePath("gioco.sh"), "#!/bin/sh\nexec sleep 30\n", true);
        QProcess p;
        p.start(s.program, s.arguments);
        QVERIFY(p.waitForStarted());
        QTRY_COMPARE(get(log), "prima\n");
        QTest::qWait(150);
        QProcess::execute("pkill", {"-TERM", "-P", QString::number(p.processId())});
        p.terminate();
        QVERIFY(p.waitForFinished(5000));
        QCOMPARE(get(log), "prima\ndopo\n");
    }
    void findsTheGraphicsCards() {
        QTemporaryDir tmp;
        const QString drm = tmp.filePath("drm");
        for (const auto &[card, bus, vendor, device, driver] : {std::tuple{"card0", "0000:00:02.0", "0x8086", "0x1234", "i915"}, {"card1", "0000:01:00.0", "0x10de", "0xabcd", "nvidia"}}) {
            const QString dir = tmp.filePath("bus/" + QString(bus));
            put(dir + "/vendor", QByteArray(vendor) + "\n");
            put(dir + "/device", QByteArray(device) + "\n");
            QDir().mkpath(tmp.filePath("drivers/" + QString(driver)));
            QFile::link(tmp.filePath("drivers/" + QString(driver)), dir + "/driver");
            QDir().mkpath(drm + '/' + card);
            QFile::link(dir, drm + '/' + card + "/device");
        }
        QDir().mkpath(drm + "/card0-HDMI-A-1");
        put(tmp.filePath("pci.ids"), "# commento\n8086  Intel Corporation\n\t1234  Alder Lake [Iride]\n\t\t1111 2222  Altro\n10de  NVIDIA Corporation\n\tabcd  GA106 [Lampo 3060]\n");
        const auto found = findGpus(drm, tmp.filePath("pci.ids"));
        QCOMPARE(found.size(), 2);
        QCOMPARE(found[0].id, "pci-0000_00_02_0");
        QCOMPARE(found[0].name, "Intel Iride");
        QVERIFY(!found[0].nvidia && found[1].nvidia);
        QCOMPARE(found[1].name, "NVIDIA Lampo 3060");
        QVERIFY(findGpus(tmp.filePath("niente")).isEmpty());
    }

    // ------------------------------------------------ da fuori
    void readsTheDescriptionOfAGame() {
        const QByteArray json = kGame1;
        const auto o = parseDetails(json, "77", "it");
        QCOMPARE(o["about"].toString(), "Un faro & il mare. Fine!");
        QCOMPARE(o["developers"].toArray().size(), 2);
        QCOMPARE(o["genres"].toArray(), QJsonArray{"25"});
        QCOMPARE(o["score"].toInt(), 81);
        QVERIFY(o["controller"].toBool());
        const QByteArray json1 = kGame2;
        QVERIFY(parseDetails(json1, "77", "it").isEmpty());
        QVERIFY(parseDetails("<html>", "77", "it").isEmpty());
        QVERIFY(detailsUrl("77", "pt").toString().contains("l=brazilian"));
        const QByteArray json2 = kGame3;
        QCOMPARE(parseProtonDb(json2), "gold");
        const QByteArray json3 = kGame4;
        QCOMPARE(parseProtonDb(json3), QString());
        const auto news = parseNews(kGame5);
        QCOMPARE(news.size(), 1); // solo pagine web
        QCOMPARE(news[0].url.toString(QUrl::FullyEncoded), "https://esempio.it/a%20b");
    }
    void readsTheFreeGames() {
        auto offer = [](const char *title, const char *slug, const char *list, const char *from, const char *until, int left) {
            return QString(R"({"id":"%1","title":"%1","productSlug":null,"keyImages":[{"type":"OfferImageTall","url":"https://c.it/alta.png"},{"type":"OfferImageWide","url":"https://c.it/larga.png"}],
                "catalogNs":{"mappings":[{"pageSlug":"%2","pageType":"productHome"}]},"offerMappings":[],"promotions":{"%3":[{"promotionalOffers":[{"startDate":"%4","endDate":"%5","discountSetting":{"discountType":"PERCENTAGE","discountPercentage":%6}}]}]}})")
                .arg(title, slug, list, from, until).arg(left);
        };
        const QString json = R"({"data":{"Catalog":{"searchStore":{"elements":[)" + QStringList{
            offer("Domani", "domani-1", "upcomingPromotionalOffers", "2030-01-02T16:00:00.000Z", "2030-01-09T16:00:00.000Z", 0),
            offer("Oggi", "oggi-1", "promotionalOffers", "2029-12-26T16:00:00.000Z", "2030-01-02T16:00:00.000Z", 0),
            offer("Scontato", "x", "promotionalOffers", "2029-12-26T16:00:00.000Z", "2030-01-02T16:00:00.000Z", 40),
            offer("Finito", "y", "promotionalOffers", "2029-11-26T16:00:00.000Z", "2029-12-02T16:00:00.000Z", 0),
            offer("Mistero", "[]", "upcomingPromotionalOffers", "2030-01-03T16:00:00.000Z", "2030-01-04T16:00:00.000Z", 0),
            R"({"id":"n","title":"Senza","promotions":null})"}.join(',') + "]}}}}";
        const auto found = parseFreeGames(json.toUtf8(), at("2030-01-01T10:00:00Z"));
        QCOMPARE(found.size(), 3);
        QVERIFY(found[0].title == "Oggi" && found[0].now && found[1].title == "Domani" && !found[1].now);
        QCOMPARE(found[0].page.toString(), "https://store.epicgames.com/p/oggi-1");
        QCOMPARE(found[0].image.toString(), "https://c.it/larga.png");
        QCOMPARE(found[0].until, at("2030-01-02T16:00:00Z"));
        QCOMPARE(found[2].page.toString(), "https://store.epicgames.com/free-games");
        QVERIFY(parseFreeGames("{}", 0).isEmpty());
    }
    void comparesVersions() {
        const QByteArray json4 = R"({"tag_name":"release","name":"Grafite v0.4.1","html_url":"https://g.it/r"})";
        QCOMPARE(parseRelease(json4).version, "0.4.1");
        const QByteArray json5 = R"({"tag_name":"v0.6.0","name":"Grafite, con 3 novità","html_url":"https://g.it/r"})";
        QCOMPARE(parseRelease(json5).version, "0.6.0");
        QVERIFY(parseRelease("{}").version.isEmpty());
        QVERIFY(isNewer("0.10.0", "0.9.9") && !isNewer("0.5.0", "0.5.0") && !isNewer("0.4.1", "0.5.0") && !isNewer("", "0.5.0"));
    }
    void choosesTheRightProtonFile() {
        const QByteArray json = kProtons1;
        const auto pc = parseRunnerReleases(json, "x86_64"), arm = parseRunnerReleases(json, "arm64");
        QCOMPARE(pc.size(), 2);
        QVERIFY(pc[0].url.toString() == "https://g.it/x86" && pc[0].sha256 == "bb" && pc[0].bytes == 7 && pc[0].date == "2030-01-02");
        QVERIFY(pc[1].sha256.isEmpty() && pc[1].sums.toString() == "https://g.it/oldsum");
        QCOMPARE(arm.size(), 1);
        QCOMPARE(arm[0].url.toString(), "https://g.it/arm");
    }
    void downloadsAndUnpacksProton() {
        QTemporaryDir tmp;
        put(tmp.filePath("src/GE-Proton99-2/proton"), "#!/usr/bin/env python3\n", true);
        put(tmp.filePath("src/GE-Proton99-2/files/lib"), QByteArray(300000, 'l'));
        QProcess::execute("tar", {"-czf", tmp.filePath("a.tar.gz"), "-C", tmp.filePath("src"), "GE-Proton99-2"});
        const QByteArray data = get(tmp.filePath("a.tar.gz"));
        FakeWeb web;
        web.pages["g.it/a.tar.gz"] = data;
        Fetcher fetcher;
        fetcher.setServer(web.url());
        const QString dir = tmp.filePath("runners");
        QDir().mkpath(dir);
        QString result = "?";
        fetcher.download(QUrl("https://g.it/a.tar.gz"), dir + "/x.scaricamento", [](qint64, qint64) {}, [&](const QString &e) { result = e; });
        QTRY_COMPARE(result, QString());
        QCOMPARE(get(dir + "/x.scaricamento"), data);
        // Un file diverso da quello pubblicato non viene neppure aperto.
        QCOMPARE(adoptRunner(dir + "/x.scaricamento", QByteArray(64, 'a'), dir, "GE-Proton99-2"), "checksum");
        QVERIFY(!QFileInfo::exists(dir + "/GE-Proton99-2") && !QFileInfo::exists(dir + "/x.scaricamento"));
        put(dir + "/x.scaricamento", data);
        QCOMPARE(adoptRunner(dir + "/x.scaricamento", QCryptographicHash::hash(data, QCryptographicHash::Sha512).toHex(), dir, "GE-Proton99-2"), QString());
        const auto own = ownRunners(dir);
        QCOMPARE(own.size(), 1);
        QVERIFY(own[0].bytes > 300000 && QFileInfo(own[0].path + "/proton").isExecutable());
        QCOMPARE(findRunners(tmp.filePath("casa"), {}, {}, dir).first().name, "GE-Proton99-2"); // e Grafite la usa
        QCOMPARE(QDir(dir).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).size(), 1); // nessun resto
        QVERIFY(!removeRunner(dir, "..") && !removeRunner(dir, "") && !removeRunner(dir, "a/b"));
        QVERIFY(removeRunner(dir, "GE-Proton99-2") && ownRunners(dir).isEmpty());
        // Un errore non lascia mezzi file.
        fetcher.download(QUrl("https://g.it/niente"), dir + "/y", [](qint64, qint64) {}, [&](const QString &e) { result = e; });
        QTRY_VERIFY(!result.isEmpty());
        QVERIFY(!QFileInfo::exists(dir + "/y"));
    }

    // ------------------------------------------------ obiettivi
    void readsTheAchievements() {
        QTemporaryDir tmp;
        auto bit = [](const char *key, const char *name, const char *hidden) {
            return vdfObject(key, vdfText("name", "ACH") + vdfObject("display", vdfObject("name", vdfText("english", name) + vdfText("italian", QByteArray(name) + " it")) + vdfObject("desc", vdfText("english", "Do it")) + vdfText("hidden", hidden)));
        };
        const QByteArray schema = vdfObject("77", vdfText("gamename", "Faro") + vdfObject("stats", vdfObject("1", vdfText("type", "INT") + vdfText("name", "passi")) +
            vdfObject("2", vdfText("type", "ACHIEVEMENTS") + vdfObject("bits", bit("0", "Primo", "0") + bit("1", "Secondo", "0") + bit("31", "Segreto", "1"))))) + '\x08';
        const QByteArray mine = vdfObject("cache", vdfInt("crc", 5) + vdfObject("1", vdfInt("data", 900)) + vdfObject("2", vdfInt("data", qint32(0x80000002)) + vdfObject("AchievementTimes", vdfInt("1", 1000) + vdfInt("31", 2000)))) + '\x08';
        put(tmp.filePath("appcache/stats/UserGameStatsSchema_77.bin"), schema);
        auto all = steamAchievements(tmp.path(), "77", "it");
        QCOMPARE(all.size(), 3); // si conoscono anche prima di averne ottenuti
        QCOMPARE(all[0].when, 0);
        put(tmp.filePath("appcache/stats/UserGameStats_123_77.bin"), mine);
        all = steamAchievements(tmp.path(), "77", "it");
        QCOMPARE(all[0].name, "Segreto it");
        QCOMPARE(all[0].when, 2000);
        QCOMPARE(all[1].name, "Secondo it");
        QCOMPARE(all[2].when, 0);
        QCOMPARE(all[0].about, "Do it"); // in inglese, se la propria lingua manca
        QVERIFY(all[0].hidden);
        QVERIFY(steamAchievements(tmp.path(), "78", "it").isEmpty());
        for (int cut = 0; cut < schema.size(); cut += 3) { // un file a metà non fa danni
            put(tmp.filePath("appcache/stats/UserGameStatsSchema_78.bin"), schema.left(cut));
            steamAchievements(tmp.path(), "78", "it");
        }
    }

    // ------------------------------------------------ altri launcher
    void readsYamlAsTheyWriteIt() {
        const auto y = parseSimpleYaml("game:\n  exe: /g/a b.exe\n  args: '-x ''y'''\n  prefix: \"/p/\\\"q\\\"\"\nsystem:\n  env:\n    A: '1'\n    B: due: tre\nscript: |\n  exe: finto\n  altro: x\nlista:\n- uno: 1\nultimo: null\n");
        QCOMPARE(y.child(u"game")->text(u"exe"), "/g/a b.exe");
        QCOMPARE(y.child(u"game")->text(u"args"), "-x 'y'");
        QCOMPARE(y.child(u"game")->text(u"prefix"), "/p/\"q\"");
        QCOMPARE(y.child(u"system")->child(u"env")->children.size(), size_t(2));
        QCOMPARE(y.child(u"system")->child(u"env")->text(u"B"), "due: tre");
        QVERIFY(!y.child(u"exe") && y.child(u"script")->text(u"exe").isEmpty());
        QVERIFY(y.child(u"ultimo")->value.isEmpty());
    }
    void bringsGamesFromOtherLaunchers() {
        QTemporaryDir tmp;
        const QString home = tmp.path();
        put(home + "/g/lut/a.exe", winProgram());
        put(home + "/g/lut/nativo.sh", "#!/bin/sh\n", true);
        { // Lutris
            QDir().mkpath(home + "/.local/share/lutris");
            auto db = QSqlDatabase::addDatabase("QSQLITE", "lutris");
            db.setDatabaseName(home + "/.local/share/lutris/pga.db");
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec("CREATE TABLE games (id INTEGER PRIMARY KEY, name TEXT, slug TEXT, runner TEXT, configpath TEXT, installed INTEGER, playtime REAL, lastplayed INTEGER)"));
            for (const char *row : {"'Alfa','wine','alfa-1',1,2.5,1000", "'Nativo','linux','nativo-1',1,0,0", "'Sparito','wine','sparito-1',1,0,0", "'Vapore','steam','vapore-1',1,0,0", "'Vecchio','linux','v',0,0,0"})
                QVERIFY(q.exec(QString("INSERT INTO games (name, runner, configpath, installed, playtime, lastplayed) VALUES (%1)").arg(row)));
            q.finish();
            db.close();
        }
        QSqlDatabase::removeDatabase("lutris");
        put(home + "/.local/share/lutris/games/alfa-1.yml", "game:\n  args: -finestra\n  exe: a.exe\n  prefix: " + (home + "/g/lut").toUtf8() + "\nsystem:\n  env:\n    LC_ALL: C\n");
        put(home + "/.config/lutris/games/nativo-1.yml", "game:\n  exe: ~/g/lut/nativo.sh\n");
        put(home + "/.local/share/lutris/games/sparito-1.yml", "game:\n  exe: /non/esiste.exe\n");
        { // Heroic
            const QString h = home + "/.config/heroic";
            put(home + "/g/lato/b.exe", winProgram());
            put(home + "/g/gog/bin/c.exe", winProgram());
            put(h + "/sideload_apps/library.json", QJsonDocument(QJsonObject{{"games", QJsonArray{QJsonObject{{"app_name", "s1"}, {"title", "Beta"}, {"install", QJsonObject{{"executable", home + "/g/lato/b.exe"}, {"platform", "Windows"}}}}}}}).toJson());
            put(h + "/GamesConfig/s1.json", QJsonDocument(QJsonObject{{"s1", QJsonObject{{"winePrefix", "~/pfx/beta"}, {"launcherArgs", "-a"}}}, {"version", "v0"}}).toJson());
            put(h + "/store/timestamp.json", R"({"s1":{"firstPlayed":"2029-01-01T00:00:00.000Z","lastPlayed":"2029-02-01T00:00:00.000Z","totalPlayed":90}})");
            put(h + "/gog_store/installed.json", QJsonDocument(QJsonObject{{"installed", QJsonArray{QJsonObject{{"appName", "555"}, {"install_path", home + "/g/gog"}, {"platform", "windows"}}}}}).toJson());
            put(h + "/store_cache/gog_library.json", R"({"games":[{"app_name":"555","title":"Gamma"}]})");
            put(home + "/g/gog/goggame-555.info", R"({"name":"Gamma","playTasks":[{"isPrimary":false,"path":"altro.exe"},{"isPrimary":true,"path":"BIN\\C.exe"}]})");
            put(h + "/legendaryConfig/legendary/installed.json", R"({"Uno":{},"Due":{}})");
        }
        put(home + "/bott/d.exe", winProgram()); // Bottles
        put(home + "/.var/app/com.usebottles.bottles/data/bottles/bottles/Giochi/bottle.yml", "Name: Giochi\nExternal_Programs:\n  aa11:\n    arguments: ''\n    name: Delta\n    path: " + (home + "/bott/d.exe").toUtf8() + "\n    removed: false\n  bb22:\n    name: Tolto\n    path: " + (home + "/bott/d.exe").toUtf8() + "\n    removed: true\n");
        const QString steam = tmp.filePath("steam"); // aggiunto a mano in Steam
        put(steam + "/userdata/11/config/shortcuts.vdf", vdfObject("shortcuts", vdfObject("0", vdfInt("appid", 9) + vdfText("AppName", "Epsilon") + vdfText("Exe", '"' + (home + "/g/lut/nativo.sh").toUtf8() + '"') + vdfText("StartDir", "\"/tmp\"") + vdfText("LaunchOptions", "A=1 %command% -b"))) + '\x08');

        const auto before = get(home + "/.local/share/lutris/pga.db");
        const auto found = findForeignLibraries(home, {steam});
        QCOMPARE(found.size(), 4);
        QCOMPARE(get(home + "/.local/share/lutris/pga.db"), before); // gli altri launcher si leggono e basta
        QCOMPARE(QDir(home + "/.local/share/lutris").entryList(QDir::Files).size(), 1);
        const auto &lutris = found[0];
        QCOMPARE(lutris.games.size(), 2);
        QCOMPARE(lutris.left, 1);
        const Game a = lutris.games[0];
        QVERIFY(a.title == "Alfa" && a.kind == Kind::Windows && a.program == home + "/g/lut/a.exe" && a.prefix == home + "/g/lut" && a.arguments == "-finestra");
        QVERIFY(a.playSeconds == 9000 && a.lastPlayed == 1000 && a.environment == "LC_ALL=C");
        QVERIFY(lutris.games[1].kind == Kind::Native && lutris.games[1].program == home + "/g/lut/nativo.sh");
        const auto &heroic = found[1];
        QCOMPARE(heroic.games.size(), 2);
        QCOMPARE(heroic.left, 2);
        QVERIFY(heroic.games[0].title == "Beta" && heroic.games[0].prefix == home + "/pfx/beta" && heroic.games[0].playSeconds == 5400 && heroic.games[0].lastPlayed == at("2029-02-01T00:00:00Z"));
        QVERIFY(heroic.games[1].title == "Gamma" && heroic.games[1].program == home + "/g/gog/bin/c.exe" && heroic.games[1].installDir == home + "/g/gog");
        QCOMPARE(found[2].name, "Bottles");
        QCOMPARE(found[2].games.size(), 1);
        QVERIFY(found[2].games[0].title == "Delta" && found[2].games[0].prefix.endsWith("/Giochi"));
        QVERIFY(found[3].games[0].title == "Epsilon" && found[3].games[0].launchOptions == "A=1 %command% -b" && found[3].games[0].workingDir == "/tmp");
        QVERIFY(findForeignLibraries(tmp.filePath("vuota"), {}).isEmpty());
    }

    // ------------------------------------------------ spazio
    void findsForgottenWindowsFiles() {
        QTemporaryDir tmp;
        const QString root = tmp.filePath("prefixes");
        put(root + "/manual_vivo/drive_c/a", QByteArray(10, 'x'));
        put(root + "/manual_morto/drive_c/a", QByteArray(5000, 'x'));
        put(root + "/proton_morto/pfx/drive_c/a", QByteArray(7000, 'x'));
        put(root + "/documenti/tesi.txt", "importante");
        put(root + "/contenitore/drive_c/dentro/pfx/x", "x");
        QFile::link(root + "/manual_vivo", root + "/collegamento");
        const auto found = findLeftovers(root, {root + "/manual_vivo", root + "/contenitore/drive_c/dentro"});
        QCOMPARE(found.size(), 2);
        QCOMPARE(found[0].name, "proton_morto"); // il più grande per primo
        QCOMPARE(found[1].bytes, 5000);
        const auto disks = disksOf({tmp.path(), tmp.filePath("non/esiste/ancora"), ""});
        QCOMPARE(disks.size(), 1);
        QVERIFY(disks[0].total >= disks[0].free && disks[0].total > 0);
    }
};

QTEST_GUILESS_MAIN(MoreTests)
#include "more_tests.moc"
