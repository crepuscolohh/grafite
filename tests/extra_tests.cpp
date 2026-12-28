// Consigli, diagnosi, giochi appena scaricati, trasloco: senza interfaccia.
#include "core/arrivals.h"
#include "core/diagnosis.h"
#include "core/suggest.h"
#include "core/transfer.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <unistd.h>

using namespace grafite;

static void put(const QString &path, const QByteArray &text = "x", qint64 when = 0) {
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    f.write(text);
    f.flush();
    if (when) f.setFileTime(QDateTime::fromSecsSinceEpoch(when), QFileDevice::FileModificationTime);
}
static QByteArray get(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(manca)");
}
static qint64 at(const char *time) { return QDateTime::fromString(QString::fromLatin1(time), "yyyy-MM-dd HH:mm").toSecsSinceEpoch(); }
static PlaySession session(const char *game, const char *from, int minutes) { return {0, game, "m", at(from), at(from) + minutes * 60, false}; }
static Game game(const char *id, const char *title = "Gioco") {
    Game g;
    g.id = id;
    g.sourceId = g.id.section(':', 1);
    g.source = g.id.startsWith("steam") ? Source::Steam : g.id.startsWith("epic") ? Source::Epic : Source::Manual;
    g.kind = g.source == Source::Steam ? Kind::Steam : Kind::Native;
    g.title = title;
    return g;
}

static QJsonObject asTheyAre(const QJsonObject &rules) { return rules; }

class ExtraTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { qputenv("TZ", "Europe/Rome"); }

    // ------------------------------------------------ statistiche e consigli

    void suggestionsFitTheTime() {
        const qint64 now = at("2026-12-25 12:00");
        Game quick = game("manual:breve"), epic = game("manual:lungo"), old = game("manual:vecchio"), fresh = game("manual:nuovo"), gone = game("manual:via"), secret = game("manual:nascosto");
        quick.playSeconds = epic.playSeconds = old.playSeconds = 50000;
        quick.lastPlayed = epic.lastPlayed = now - 86400;
        old.lastPlayed = now - 200 * 86400;
        gone.availability = Availability::NotInstalled;
        secret.hidden = true;
        const QList<Game> all{quick, epic, old, fresh, gone, secret};
        const QHash<QString, qint64> usual{{quick.id, 1500}, {epic.id, 3 * 3600}};
        for (quint32 turn = 0; turn < 20; ++turn) {
            const auto few = suggestGames(all, usual, 30, now, turn);
            QCOMPARE(few.first().gameId, quick.id); // 25 minuti di solito, mezz'ora a disposizione
            QCOMPARE(few.first().why, Suggestion::Why::Fits);
            for (const auto &s : few) QVERIFY(s.gameId != epic.id && s.gameId != gone.id && s.gameId != secret.id);
        }
        const auto any = suggestGames(all, usual, 0, now, 1);
        QCOMPARE(any.size(), 4);
        for (const auto &s : any)
            QCOMPARE(s.why, s.gameId == old.id ? Suggestion::Why::Forgotten : s.gameId == fresh.id ? Suggestion::Why::NeverPlayed : Suggestion::Why::KeepGoing);
        QCOMPARE(usualLength({session("a", "2026-01-01 10:00", 10), session("a", "2026-01-02 10:00", 40), session("a", "2026-01-03 10:00", 300), session("b", "2026-01-03 10:00", 0)}),
                 (QHash<QString, qint64>{{"a", 2400}}));
    }

    // ------------------------------------------------ perché non parte?

    void diagnosis_data() {
        QTest::addColumn<bool>("windows");
        QTest::addColumn<QByteArray>("log");
        QTest::addColumn<QString>("id");
        QTest::addColumn<int>("fix");
        QTest::addColumn<QString>("value");
        using F = Finding::Fix;
        auto row = [](const char *name, bool windows, const char *log, const char *id, F fix, const char *value) {
            QTest::newRow(name) << windows << QByteArray(log) << QString(id) << int(fix) << QString(value);
        };
        row("libreria", false, "./game: error while loading shared libraries: libSDL2-2.0.so.0: cannot open shared object file: No such file or directory\n", "library", F::CopyCommand, "sudo apt install libsdl2-2.0-0");
        row("libreria rara", false, "./game: error while loading shared libraries: libfoo.so.3: cannot open shared object file: No such file\n", "library", F::None, "");
        row("fuse", false, "dlopen(): error loading libfuse.so.2\n\nAppImages require FUSE to run.\n", "fuse", F::Environment, "APPIMAGE_EXTRACT_AND_RUN=1");
        row("glibc", false, "./game: /lib/x86_64-linux-gnu/libc.so.6: version `GLIBC_2.41' not found (required by ./game)\n", "glibc", F::None, "");
        row("sandbox", false, "[1:FATAL:setuid_sandbox_host.cc(158)] The SUID sandbox helper binary was found, but is not configured correctly.\n", "sandbox", F::None, "");
        row("altro processore", false, "/bin/sh: 1: ./game: Exec format error\n", "architecture", F::None, "");
        row("disco pieno", true, "write: No space left on device\n", "space", F::None, "");
        row("vulkan", true, "err:   DxvkInstance: Failed to create instance\ninfo:  DXVK: No adapters found. Please check your device filter settings\n", "vulkan", F::Environment, "PROTON_USE_WINED3D=1");
        row("prefix rotto", true, "wine: could not load kernel32.dll, status c0000135\n", "prefix", F::NewPrefix, "");
        row("dll", true, "0024:err:module:import_dll Library MSVCP140.dll (which is needed by L\"Z:\\\\g\\\\Game.exe\") not found\n"
                         "0024:err:module:import_dll Library VCRUNTIME140.dll (which is needed by L\"Z:\\\\g\\\\Game.exe\") not found\n"
                         "0024:err:module:import_dll Library d3dx9_43.dll (which is needed by L\"Z:\\\\g\\\\Game.exe\") not found\n", "dll", F::Winetricks, "vcrun2022 d3dx9");
        row("dll del gioco", true, "0024:err:module:import_dll Library mygame_core.dll (which is needed by L\"Z:\\\\g\\\\Game.exe\") not found\n", "runner", F::Runner, "proton:GE");
        row("anti-cheat", true, "Launching EasyAntiCheat_EOS_Setup\n", "anticheat", F::None, "");
        row("niente", true, "fixme:ver:GetCurrentPackageId stub\n", "runner", F::Runner, "proton:GE");
    }

    void diagnosis() {
        QFETCH(bool, windows);
        QFETCH(QByteArray, log);
        QFETCH(QString, id);
        QFETCH(int, fix);
        QFETCH(QString, value);
        QTemporaryDir dir;
        Game g = game("manual:x");
        g.program = dir.filePath(windows ? "Game.exe" : "game");
        put(g.program);
        QFile(g.program).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        g.kind = windows ? Kind::Windows : Kind::Native;
        LaunchContext c;
        c.runners = {{"proton:9", "Proton 9", Runner::Type::Proton, "/p9"}, {"proton:GE", "GE-Proton", Runner::Type::Proton, "/ge"}};
        c.defaultRunnerId = "proton:9";
        c.tools.winetricks = "/usr/bin/winetricks";
        const auto found = diagnose(g, c, "prima riga\n" + log + "ultima riga\n");
        QVERIFY(!found.isEmpty());
        QCOMPARE(found.first().id, id);
        QCOMPARE(int(found.first().fix), fix);
        QCOMPARE(found.first().value, value);
        QVERIFY(!found.first().title.isEmpty() && !found.first().about.isEmpty());
        if (id != "runner") QVERIFY(log.simplified().contains(found.first().clue.toUtf8()) && !found.first().clue.contains("prima riga"));
    }

    void diagnosisLooksAtTheFile() {
        QTemporaryDir dir;
        Game g = game("manual:x");
        g.program = dir.filePath("game");
        LaunchContext c;
        QCOMPARE(diagnose(g, c, {}).first().fix, Finding::Fix::ChooseFile);
        put(g.program);
        QCOMPARE(diagnose(g, c, {}).first().fix, Finding::Fix::Executable);
        QFile(g.program).setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        QVERIFY(diagnose(g, c, {}).isEmpty()); // niente da dire: meglio tacere che inventare
        g.kind = Kind::Windows;
        QCOMPARE(diagnose(g, c, {}).first().id, "no-runner");
        g.kind = Kind::Steam;
        QVERIFY(diagnose(g, c, "error while loading shared libraries: libSDL2-2.0.so.0: cannot open").isEmpty());
    }

    // ------------------------------------------------ giochi appena scaricati

    void arrivalsWaitForTheEnd() {
        QTemporaryDir dir;
        put(dir.filePath("Vecchio-setup.exe"), "MZ vecchio");
        QTest::qWait(1100);
        const qint64 since = QDateTime::currentSecsSinceEpoch();
        Arrivals a;
        a.setPatience(150);
        QStringList titles;
        connect(&a, &Arrivals::found, this, [&](const QList<Candidate> &all) { for (const auto &c : all) titles << c.title; });
        a.watch({dir.path(), dir.filePath("non-esiste")}, since);
        put(dir.filePath("Hollow_Tide-1.2-x86_64.AppImage"), QByteArray("\x7f" "ELF\2\1\1\0AI\2", 11) + QByteArray(100, 0));
        put(dir.filePath("appunti.pdf"), "%PDF");
        put(dir.filePath("installa.sh"), "#!/bin/sh");
        put(dir.filePath("Grande.exe.part"), "MZ");
        put(dir.filePath("Grande.exe"), "MZ"); // Firefox: finché c'è il .part non è finito
        QTRY_COMPARE(titles, QStringList("Hollow Tide"));
        QFile::remove(dir.filePath("Grande.exe.part"));
        QTRY_COMPARE(titles.size(), 2);
        QCOMPARE(titles[1], "Grande");
        put(dir.filePath("altro.txt"));
        QTest::qWait(500);
        QCOMPARE(titles.size(), 2); // ognuno si propone una volta sola
        a.stop();
        put(dir.filePath("Dopo.exe"), "MZ");
        QTest::qWait(400);
        QCOMPARE(titles.size(), 2);
    }

    // ------------------------------------------------ database e trasloco

    void databaseKeepsProfilesDiaryAndAlbum() {
        QTemporaryDir dir;
        Database db(dir.filePath("l.db"));
        Game g = game("manual:a");
        g.arguments = "-normale";
        db.save(g);
        const auto id = db.addProfile({0, g.id, " Portatile ", {{"arguments", "-basso"}, {"gamemode", true}}});
        QVERIFY(id && !db.addProfile({0, g.id, "  ", {}}));
        auto p = db.profiles(g.id).first();
        QCOMPARE(p.name, "Portatile");
        const Game with = withProfile(g, p);
        QVERIFY(with.arguments == "-basso" && with.gamemode && with.title == g.title);
        p.data["arguments"] = "-medio";
        QVERIFY(db.saveProfile(p));
        QCOMPARE(db.profiles().first().data["arguments"].toString(), "-medio");
        const qint64 e = db.addEntry({0, g.id, 100, "Al ponte\n"});
        db.addEntry({0, g.id, 200, "Alla torre"});
        QVERIFY(!db.addEntry({0, g.id, 300, "  "}));
        QCOMPARE(db.diary(g.id).first().text, "Alla torre");
        db.setEntry(e, "");
        QCOMPARE(db.diary().size(), 1);
        db.addShots({{"/a.png", g.id, 5}, {"/a.png", g.id, 6}, {"/b.png", g.id, 9}});
        QCOMPARE(db.shots(g.id).first().path, "/b.png");
        QCOMPARE(db.shots().size(), 2);
        db.remove(g.id, false); // con il gioco se ne va ciò che lo riguarda
        QVERIFY(db.profiles().isEmpty() && db.diary().isEmpty() && db.shots().isEmpty());
    }

    void oldLibrariesAreUpgraded() {
        QTemporaryDir dir;
        const QString path = dir.filePath("l.db");
        {
            Database db(path);
            db.save(game("manual:a", "Vecchio"));
            db.createCollection("Preferiti veri");
        }
        { // com'era con la 0.3.0
            auto old = QSqlDatabase::addDatabase("QSQLITE", "vecchio");
            old.setDatabaseName(path);
            QVERIFY(old.open());
            QSqlQuery q(old);
            for (const char *sql : {"DROP TABLE profiles", "DROP TABLE diary", "DROP TABLE shots", "ALTER TABLE games DROP COLUMN gpu", "ALTER TABLE games DROP COLUMN fps_limit", "ALTER TABLE games DROP COLUMN before_run", "ALTER TABLE games DROP COLUMN after_run", "ALTER TABLE games DROP COLUMN status", "ALTER TABLE games DROP COLUMN status_at", "ALTER TABLE games DROP COLUMN rating", "ALTER TABLE games DROP COLUMN info", "ALTER TABLE collections DROP COLUMN rules", "PRAGMA user_version = 2"})
                QVERIFY2(q.exec(sql), sql);
        }
        QSqlDatabase::removeDatabase("vecchio");
        Database db(path);
        QVERIFY2(db.isOpen(), qPrintable(db.lastError()));
        QCOMPARE(db.games().first().title, "Vecchio");
        QVERIFY(db.collections().first().name == "Preferiti veri" && db.collections().first().rules.isEmpty());
        QVERIFY(db.addEntry({0, "manual:a", 1, "ok"}));
    }

    void opensALibraryFromAnotherComputer() {
        QTemporaryDir dir;
        const transfer::Places p{dir.filePath("dati"), dir.path(), dir.filePath("dati/saves")};
        QDir().mkpath(p.dataDir);
        put(dir.filePath("Giochi/aurora.sh"));
        put(dir.filePath("x/art/a.jpg"), "copertina");
        put(dir.filePath("x/library.json"), R"({"grafite":1,"madeAt":777,"games":[
            {"id":"manual:a","source":2,"kind":0,"title":"Aurora","program":"~/Giochi/aurora.sh","cover":"@/art/a.jpg","playSeconds":7200},
            {"id":"steam:730","source":0,"kind":2,"title":"Strike","sourceId":"730"}],
            "sessions":[["manual:a",1000,4600]],"diary":[["manual:a",5000,"Davanti al cancello"]],
            "profiles":[{"game":"manual:a","name":"Lento","data":{"arguments":"-low"}}],
            "collections":[{"name":"Brevi","rules":{"any":false,"rules":[{"field":"played","op":"less","value":2}]},"games":[]},{"name":"Sera","games":["steam:730"]}],
            "settings":{"theme":"carta","licence:token":"altrui"}})");
        QProcess::execute("tar", {"-czf", dir.filePath("x.grafite"), "-C", dir.filePath("x"), "library.json", "art"});
        const auto package = transfer::open(dir.filePath("x.grafite"), p);
        QCOMPARE(package.error, "");
        QVERIFY(package.games == 2 && package.sessions == 1 && package.entries == 1 && package.madeAt == 777);
        QVERIFY(transfer::adoptFiles(package, p));
        Database db(p.dataDir + "/library.db");
        for (int again = 0; again < 2; ++again) // unirla due volte non raddoppia niente
            QCOMPARE(transfer::merge(db, package.library, p, asTheyAre).added, again ? 0 : 2);
        const Game a = *db.game("manual:a");
        QVERIFY(a.program == dir.filePath("Giochi/aurora.sh") && a.availability == Availability::Installed && a.playSeconds == 7200);
        QCOMPARE(get(a.cover), "copertina");
        // Anche ciò che si vede solo con Pro si conserva: un giorno può servire.
        QVERIFY(db.diary().size() == 1 && db.profiles().size() == 1 && db.collections().size() == 2);
        QVERIFY(!db.collections().first().rules.isEmpty() && db.collections()[1].count == 1);
        QVERIFY(db.setting("theme") == "carta" && db.setting("licence:token").isEmpty());
        transfer::discard(package);
    }

    void mergingKeepsWhatIsHere() {
        QTemporaryDir dir;
        const transfer::Places p{dir.path(), dir.path(), dir.filePath("s")};
        Database db(dir.filePath("l.db"));
        Game mine = game("steam:1", "Mio");
        mine.notes = "qui";
        mine.playSeconds = 500;
        mine.lastPlayed = 900;
        mine.program = "/steam";
        mine.launchOptions = "-mio";
        mine.availability = Availability::Installed;
        db.save(mine);
        QJsonObject other{{"id", "steam:1"}, {"source", 0}, {"kind", 2}, {"title", "Altro"}, {"notes", "là"}, {"playSeconds", 300}, {"lastPlayed", 1000},
                          {"launchOptions", "-altro"}, {"favorite", true}, {"program", "/altro"}};
        const QJsonObject bad{{"id", ""}, {"source", 99}, {"title", "x"}};
        transfer::merge(db, {{"grafite", 1}, {"games", QJsonArray{other, bad, "?"}}, {"sessions", QJsonArray{QJsonArray{"ignoto", 1, 2}, QJsonArray{"steam:1", 50, 10}}}}, p, asTheyAre);
        const Game g = *db.game("steam:1");
        QCOMPARE(db.games().size(), 1);
        QVERIFY(g.title == "Mio" && g.program == "/steam" && g.launchOptions == "-mio" && g.favorite && g.availability == Availability::Installed);
        QVERIFY(g.playSeconds == 500 && g.lastPlayed == 1000 && g.notes == "qui\n\nlà");
        QVERIFY(db.closedSessions().isEmpty());
    }

    void refusesStrangePackages() {
        QTemporaryDir dir;
        const transfer::Places p{dir.filePath("dati"), dir.path(), dir.filePath("dati/saves")};
        put(dir.filePath("foto.jpg"), "non è un archivio");
        QCOMPARE(transfer::open(dir.filePath("foto.jpg"), p).error, "format");
        auto pack = [&](const QByteArray &json, const QStringList &extra = {}) {
            put(dir.filePath("x/library.json"), json);
            QProcess::execute("tar", QStringList{"-czPf", dir.filePath("x.grafite"), "-C", dir.filePath("x"), "library.json"} + extra);
            return transfer::open(dir.filePath("x.grafite"), p);
        };
        QCOMPARE(pack("{}").error, "format");
        QCOMPARE(pack(R"({"grafite":2,"games":[]})").error, "newer");
        // Collegamenti e percorsi che portano fuori dalla cartella
        put(dir.filePath("segreto.txt"), "segreto");
        QDir().mkpath(dir.filePath("x/art"));
        QFile::link(dir.filePath("segreto.txt"), dir.filePath("x/art/furbo.jpg"));
        put(dir.filePath("x/art/buona.jpg"), "ok");
        QCOMPARE(pack(R"({"grafite":1,"games":[]})", {"--transform=s,^segreto,../../fuori,", "-C", dir.path(), "segreto.txt"}).error, "format");
        const auto tricky = pack(R"({"grafite":1,"games":[]})", {"art"});
        QCOMPARE(tricky.error, "");
        QVERIFY(transfer::adoptFiles(tricky, p));
        QCOMPARE(QDir(p.dataDir + "/art").entryList(QDir::Files | QDir::System), QStringList("buona.jpg"));
        QVERIFY(!QFileInfo::exists(dir.filePath("fuori.txt")) && !QFileInfo::exists(dir.filePath("dati/fuori.txt")));
        transfer::discard(tricky);
        transfer::discard({dir.path(), {}, 0, 0, 0, 0, 0, {}}); // elimina solo cartelle sue
        QVERIFY(QFileInfo::exists(dir.filePath("segreto.txt")));
    }
};

QTEST_GUILESS_MAIN(ExtraTests)
#include "extra_tests.moc"
