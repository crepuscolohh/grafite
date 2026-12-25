#include "core/artwork.h"
#include "core/desktopentries.h"
#include "core/importer.h"
#include "core/launcher.h"
#include "core/peicon.h"
#include "core/processes.h"
#include "core/shellwords.h"
#include "core/themes.h"
#include "core/translator.h"
#include "core/vdf.h"

#include <QBuffer>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using namespace grafite;

namespace {

void write(const QString &path, const QByteArray &data, bool executable = false) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    f.write(data);
    f.close();
    if (executable)
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

QByteArray le32(quint32 v) {
    v = qToLittleEndian(v);
    return QByteArray(reinterpret_cast<const char *>(&v), 4);
}

const QByteArray kElf = QByteArray("\x7f" "ELF\2\1\1\0\0\0\0\0\0\0\0\0\2\0", 18) + QByteArray(64, '\0');
const QByteArray kExe = QByteArray("MZ") + QByteArray(100, '\0');

QByteArray manifest(const char *id, const char *name, int flags = 4) {
    return QByteArray("\"AppState\"\n{\n\t\"appid\"\t\"") + id + "\"\n\t\"name\"\t\"" + name +
           "\"\n\t\"StateFlags\"\t\"" + QByteArray::number(flags) + "\"\n\t\"installdir\"\t\"" + name +
           "\"\n\t\"SizeOnDisk\"\t\"1000\"\n}\n";
}

const Game *find(const QList<Game> &games, const QString &id) {
    for (const auto &g : games)
        if (g.id == id)
            return &g;
    return nullptr;
}

QString value(const LaunchSpec &spec, const QString &name) {
    QString out;
    for (const auto &[k, v] : spec.environment)
        if (k == name)
            out = v;
    return out;
}

Game native(const QString &program) {
    Game g;
    g.id = QStringLiteral("manual:test");
    g.title = QStringLiteral("Test");
    g.program = program;
    return g;
}

} // namespace

class CoreTests : public QObject {
    Q_OBJECT

    // Una cartella Steam con una libreria collegata, un disco scollegato e qualche partita.
    static void makeSteam(const QString &home) {
        const QString root = home + "/.steam/debian-installation";
        write(root + "/steamapps/libraryfolders.vdf",
              "\"libraryfolders\" { \"0\" { \"path\" \"" + root.toUtf8() + "\" \"apps\" { \"10\" \"1\" } }\n"
              "\"1\" { \"path\" \"/media/nobody/Gone\" \"apps\" { \"20\" \"1\" \"30\" \"1\" } } }");
        write(root + "/steamapps/appmanifest_10.acf", manifest("10", "Half & \\\"Life\\\""));
        write(root + "/steamapps/appmanifest_1628350.acf", manifest("1628350", "Steam Linux Runtime 3.0 (sniper)"));
        write(root + "/steamapps/appmanifest_11.acf", "\"AppState\" { \"appid\" \"11\" \"name\" \"Trunc"); // rovinato
        write(root + "/appcache/librarycache/10/abc/library_capsule.jpg", "x");
        write(root + "/appcache/librarycache/10/library_hero.jpg", "x");
        write(root + "/config/loginusers.vdf", "\"users\" { \"76561197960265729\" { \"MostRecent\" \"1\" } }");
        write(root + "/userdata/1/config/localconfig.vdf",
              "\"UserLocalConfigStore\" { \"Software\" { \"valve\" { \"Steam\" { \"Apps\" {"
              "\"10\" { \"LastPlayed\" \"500\" \"Playtime\" \"3\" } \"40\" { \"LastPlayed\" \"9\" \"Playtime\" \"60\" } } } } } }");
        // appinfo a pezzi: i nomi di 20 (sul disco scollegato) e 40 (giocato, non installato).
        const QByteArray keys("appinfo\0common\0name\0type\0", 25);
        auto app = [](const char *name) {
            QByteArray v(20, 'h');
            v += '\0' + le32(0) + '\0' + le32(1);
            v += '\1' + le32(2) + name + '\0' + '\1' + le32(3) + "Game" + '\0';
            return v + "\x08\x08\x08";
        };
        const QByteArray a = app("Unplugged"), b = app("Played Before");
        const QByteArray index = le32(20) + le32(0) + le32(a.size()) + le32(4) + le32(0) + // i byte in più variano da voce a voce
                                 le32(40) + le32(a.size()) + le32(b.size()) + le32(8) + QByteArray(8, '\0');
        write(root + "/appcache/appinfo/appinfo_00.vdf",
              le32(0x0756442a) + le32(1) + le32(0) + le32(256) + le32(2) + le32(index.size()) + le32(4) + le32(keys.size()) +
                  le32(a.size() + b.size()) + QByteArray(8, '\0') + index + keys + a + b);
    }

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void vdfReadsNestedValues() {
        const auto v = parseVdf("// note\n\"A\" { \"b\" \"x\\\\y\" [$LINUX] C { d e } }");
        QVERIFY(v);
        QCOMPARE(v->path({u"a"})->text(u"B"), QStringLiteral("x\\y"));
        QCOMPARE(v->path({u"a", u"c"})->text(u"d"), QStringLiteral("e"));
    }
    void vdfRejectsBrokenText_data() {
        QTest::addColumn<QByteArray>("text");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("open quote") << QByteArray("\"a\" \"b");
        QTest::newRow("open brace") << QByteArray("\"a\" { \"b\" \"c\"");
        QTest::newRow("extra brace") << QByteArray("\"a\" \"b\" }");
        QTest::newRow("key only") << QByteArray("\"a\"");
        QTest::newRow("too deep") << QByteArray("a{").repeated(5000);
        QTest::newRow("binary") << QByteArray("\0\1\2{\3", 5);
    }
    void vdfRejectsBrokenText() {
        QFETCH(QByteArray, text);
        QVERIFY(!parseVdf(text));
    }

    void shellWordsRoundTrip() {
        QCOMPARE(splitWords("a 'b c' \"d \\\" e\" f\\ g ''"), (QStringList{"a", "b c", "d \" e", "f g", ""}));
        const QStringList odd{"it's", "a b", "", "x&y", "è \"q\"", "$HOME", "back\\slash"};
        QCOMPARE(splitWords(joinWords(odd)), odd);
    }

    void steamFindsGamesInEveryState() {
        QTemporaryDir home;
        makeSteam(home.path());
        const auto installs = findSteamInstalls(home.path());
        QCOMPARE(installs.size(), 1);
        const auto games = scanSteam(installs.first());

        const Game *installed = find(games, "steam:10");
        QVERIFY(installed);
        QCOMPARE(installed->title, QStringLiteral("Half & \"Life\""));
        QCOMPARE(installed->availability, Availability::Installed);
        QCOMPARE(installed->playSeconds, 180);
        QVERIFY(installed->cover.endsWith("library_capsule.jpg"));
        QVERIFY(installed->hero.endsWith("library_hero.jpg"));

        const Game *unplugged = find(games, "steam:20");
        QVERIFY(unplugged);
        QCOMPARE(unplugged->title, QStringLiteral("Unplugged"));
        QCOMPARE(unplugged->availability, Availability::Unavailable);
        QVERIFY(find(games, "steam:30")); // nome sconosciuto, ma segnalato

        const Game *before = find(games, "steam:40");
        QVERIFY(before);
        QCOMPARE(before->availability, Availability::NotInstalled);
        QVERIFY(!find(games, "steam:1628350")); // un runtime, non un gioco
        QVERIFY(!find(games, "steam:11"));
        QCOMPARE(games.size(), 4);
    }
    void steamAbsent() {
        QTemporaryDir home;
        QVERIFY(findSteamInstalls(home.path()).isEmpty());
    }
    void steamSurvivesGarbageAppInfo() {
        QTemporaryDir home;
        makeSteam(home.path());
        const QString root = home.path() + "/.steam/debian-installation";
        QFile f(root + "/appcache/appinfo/appinfo_00.vdf");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray good = f.readAll();
        f.close();
        for (int cut = 0; cut < good.size(); ++cut) {
            write(root + "/appcache/appinfo/appinfo_00.vdf", good.left(cut));
            steamAppInfo(root);
            QByteArray flipped = good;
            flipped[cut] = char(~flipped[cut]);
            write(root + "/appcache/appinfo/appinfo_00.vdf", flipped);
            steamAppInfo(root);
        }
    }

    void rescanKeepsWhatThePersonChanged() {
        Database db(":memory:");
        QVERIFY2(db.isOpen(), qPrintable(db.lastError()));
        Game g;
        g.id = "steam:1"; g.source = Source::Steam; g.sourceId = "1"; g.kind = Kind::Steam; g.title = "Original"; g.cover = "a";
        QCOMPARE(db.mergeScan(Source::Steam, {g}).added, 1);
        Game mine = *db.game("steam:1");
        mine.title = "Mine"; mine.titleEdited = true; mine.cover = "b"; mine.artEdited = true;
        mine.favorite = true; mine.notes = "n"; mine.playSeconds = 100;
        QVERIFY(db.save(mine));
        const auto c = db.createCollection("Co-op");
        QVERIFY(c && db.setInCollection("steam:1", *c, true));

        g.title = "Renamed by store"; g.cover = "c"; g.playSeconds = 50; g.availability = Availability::Unavailable;
        db.mergeScan(Source::Steam, {g});
        const Game after = *db.game("steam:1");
        QCOMPARE(after.title, QStringLiteral("Mine"));
        QCOMPARE(after.cover, QStringLiteral("b"));
        QVERIFY(after.favorite);
        QCOMPARE(after.notes, QStringLiteral("n"));
        QCOMPARE(after.playSeconds, 100);
        QCOMPARE(after.availability, Availability::Unavailable);
        QCOMPARE(db.collectionsOf("steam:1"), QList<qint64>{*c});
    }
    void rescanWithUnpluggedDisk() {
        Database db(":memory:");
        Game g;
        g.id = "steam:30"; g.source = Source::Steam; g.sourceId = "30"; g.title = "Known";
        db.mergeScan(Source::Steam, {g});
        g.title.clear(); // il disco non c'è più e Steam non conosce più il nome
        g.availability = Availability::Unavailable;
        Game unknown = g;
        unknown.id = "steam:31"; unknown.sourceId = "31";
        db.mergeScan(Source::Steam, {g, unknown});
        QCOMPARE(db.games().size(), 1);
        QCOMPARE(db.game("steam:30")->title, QStringLiteral("Known"));
        QCOMPARE(db.game("steam:30")->availability, Availability::Unavailable);
    }
    void removedGamesStayRemoved() {
        Database db(":memory:");
        Game g;
        g.id = "menu:x.desktop"; g.source = Source::Menu; g.sourceId = "x.desktop"; g.title = "X";
        db.mergeScan(Source::Menu, {g});
        db.remove(g.id, true);
        QCOMPARE(db.mergeScan(Source::Menu, {g}).added, 0);
        db.clearIgnored();
        QCOMPARE(db.mergeScan(Source::Menu, {g}).added, 1);
        db.mergeScan(Source::Menu, {}); // disinstallato e mai toccato
        QVERIFY(db.games().isEmpty());
    }
    void uninstalledSteamGameKeepsHistory() {
        Database db(":memory:");
        Game g;
        g.id = "steam:1"; g.source = Source::Steam; g.sourceId = "1"; g.title = "T"; g.playSeconds = 9;
        db.mergeScan(Source::Steam, {g});
        db.mergeScan(Source::Steam, {});
        QCOMPARE(db.game("steam:1")->availability, Availability::NotInstalled);
        QCOMPARE(db.game("steam:1")->playSeconds, 9);
    }
    void databaseReopens() {
        QTemporaryDir dir;
        const QString path = dir.filePath("library.db");
        {
            Database db(path);
            QVERIFY(db.save(native("/bin/true")));
            db.setSetting("theme", "nero");
            db.setSetting("theme", "fumo");
        }
        Database db(path);
        QCOMPARE(db.games().size(), 1);
        QCOMPARE(db.setting("theme"), QStringLiteral("fumo"));
        QVERIFY(!db.createCollection("  "));
        QVERIFY(db.createCollection("A"));
        QVERIFY(!db.createCollection("a")); // stesso nome, maiuscole diverse
    }

    void menuFindsGamesOnly() {
        QTemporaryDir dir;
        const QString apps = dir.path();
        const QByteArray head = "[Desktop Entry]\nType=Application\nCategories=Game;\n";
        write(apps + "/fun.desktop", head + "Name=Fun\nName[it]=Divertente\nExec=env A=1 \"/bin/true\" --x %U\nIcon=fun\n"
                                            "[Desktop Action Other]\nName=Nope\nExec=/bin/false\n");
        write(apps + "/hidden.desktop", head + "Name=Hidden\nExec=true\nNoDisplay=true\n");
        write(apps + "/shortcut.desktop", head + "Name=S\nExec=steam steam://rungameid/1\n");
        write(apps + "/com.usebottles.bottles.desktop", head + "Name=Bottles\nExec=bottles\n");
        write(apps + "/steam.desktop", head + "Name=Steam\nExec=steam\n");
        write(apps + "/editor.desktop", "[Desktop Entry]\nType=Application\nName=E\nExec=true\nCategories=Office;\n");
        write(apps + "/dolphin.desktop", head + "Categories=Game;Emulator;\nName=Dolphin\nExec=true\n");
        write(apps + "/steamworld.desktop", head + "Name=SteamWorld\nExec=true\n"); // non è Steam
        const auto games = scanMenu({apps}, "it");
        QCOMPARE(games.size(), 2);
        const Game *fun = find(games, "menu:fun.desktop");
        QVERIFY(fun);
        QCOMPARE(fun->title, QStringLiteral("Divertente"));
        QCOMPARE(fun->program, QStringLiteral("env"));
        QCOMPARE(splitWords(fun->arguments), (QStringList{"A=1", "/bin/true", "--x"}));
        QCOMPARE(execWords("/usr/bin/flatpak run --file-forwarding app @@u %u @@ 50%%"),
                 (QStringList{"/usr/bin/flatpak", "run", "--file-forwarding", "app", "50%"}));
    }

    void launchOptionsFollowSteamSyntax() {
        LaunchContext c;
        Game g = native("/games/My Game/run me.sh");
        g.arguments = "-a 'b c'";
        g.environment = "X=1\nnot a variable\nY=two words";
        g.launchOptions = "Z=3 wrap --flag %command% -last";
        auto s = buildLaunch(g, c);
        QVERIFY(s.ok());
        QCOMPARE(QStringList{s.program} + s.arguments,
                 (QStringList{"wrap", "--flag", "/games/My Game/run me.sh", "-a", "b c", "-last"}));
        QCOMPARE(value(s, "X"), QStringLiteral("1"));
        QCOMPARE(value(s, "Y"), QStringLiteral("two words"));
        QCOMPARE(value(s, "Z"), QStringLiteral("3"));
        QCOMPARE(s.workingDir, QStringLiteral("/games/My Game"));

        g.launchOptions = "-only -args";
        s = buildLaunch(g, c);
        QCOMPARE(s.program, g.program);
        QCOMPARE(s.arguments.mid(2), (QStringList{"-only", "-args"}));
    }
    void launchWrappersNeedTheirTool() {
        LaunchContext c;
        Game g = native("/g");
        g.gamemode = g.mangohud = g.gamescope = true;
        g.gamescopeArgs = "-W 1920 -f";
        QCOMPARE(buildLaunch(g, c).program, QStringLiteral("/g")); // niente di installato: parte lo stesso
        c.tools = {"", "/gm", "/mh", "/gs", ""};
        const auto s = buildLaunch(g, c);
        QCOMPARE(QStringList{s.program} + s.arguments, (QStringList{"/gm", "/gs", "-W", "1920", "-f", "--", "/mh", "/g"}));
    }
    void launchWindowsGames() {
        LaunchContext c;
        c.prefixRoot = "/prefixes";
        Game g = native("/g/Game.exe");
        g.kind = Kind::Windows;
        QVERIFY(!buildLaunch(g, c).ok()); // spiega cosa manca
        c.runners = {{"proton:/p", "Proton 9.0", Runner::Type::Proton, "/p"}, {"wine", "Wine", Runner::Type::Wine, "/usr/bin/wine"}};

        auto s = buildLaunch(g, c);
        QCOMPARE(QStringList{s.program} + s.arguments, (QStringList{"/p/proton", "waitforexitandrun", "/g/Game.exe"}));
        QCOMPARE(value(s, "STEAM_COMPAT_DATA_PATH"), QStringLiteral("/prefixes/manual_test"));

        c.tools.umu = "/umu-run";
        s = buildLaunch(g, c);
        QCOMPARE(s.program, QStringLiteral("/umu-run"));
        QCOMPARE(value(s, "PROTONPATH"), QStringLiteral("/p"));

        g.runner = "wine";
        g.prefix = "/mine";
        g.program = "/g/setup.msi";
        s = buildLaunch(g, c);
        QCOMPARE(QStringList{s.program} + s.arguments, (QStringList{"/usr/bin/wine", "msiexec", "/i", "/g/setup.msi"}));
        QCOMPARE(value(s, "WINEPREFIX"), QStringLiteral("/mine"));

        g.runner = "proton:/deleted"; // ripiega invece di fallire
        QVERIFY(buildLaunch(g, c).ok());
    }
    void launchSteamAndRoms() {
        LaunchContext c;
        Game g;
        g.id = "steam:7"; g.kind = Kind::Steam; g.sourceId = "7"; g.program = "/flat";
        QVERIFY(!buildLaunch(g, c).ok());
        c.steam = {{"/deb", "Steam", {"steam"}}, {"/flat", "Steam (Flatpak)", {"flatpak", "run", "com.valvesoftware.Steam"}}};
        const auto s = buildLaunch(g, c);
        QCOMPARE(QStringList{s.program} + s.arguments,
                 (QStringList{"flatpak", "run", "com.valvesoftware.Steam", "-silent", "steam://rungameid/7"}));

        Game rom = native("/roms/Zelda.gba");
        rom.kind = Kind::Rom;
        c.emulators = {{"mgba", "mGBA", {}, {"gba"}}};
        QVERIFY(!buildLaunch(rom, c).ok());
        c.emulators[0].command = QStringList{"/mgba", "-f"};
        QCOMPARE(buildLaunch(rom, c).arguments, (QStringList{"-f", "/roms/Zelda.gba"}));
    }

    void followsAGameUntilItsLastProcessEnds() {
        QTemporaryDir dir;
        const QString script = dir.filePath("my game/it's & co.sh");
        // Lo script termina subito; il gioco è il processo figlio.
        write(script, "#!/bin/sh\necho \"hello $1\"\nsetsid sleep 2 &\n", true);
        Database db(":memory:");
        Game g = native(script);
        g.arguments = "'big world'";
        db.save(g);
        Launcher launcher(db, dir.filePath("logs"));
        launcher.setPollInterval(200);
        QSignalSpy finished(&launcher, &Launcher::finished);
        QCOMPARE(launcher.launch(g), QString());
        QVERIFY(!launcher.launch(g).isEmpty()); // due volte insieme non si può
        QTest::qWait(1000);
        QVERIFY(launcher.isActive(g.id));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
        QVERIFY(finished[0][1].toLongLong() >= 2);
        QVERIFY(db.game(g.id)->playSeconds >= 2);
        QVERIFY(db.openSessions().isEmpty());
        QFile log(launcher.logPath(g.id));
        QVERIFY(log.open(QIODevice::ReadOnly));
        QCOMPARE(log.readAll(), QByteArray("hello big world\n"));
    }
    void stopEndsAStubbornGame() {
        QTemporaryDir dir;
        const QString script = dir.filePath("stubborn.sh");
        write(script, "#!/bin/sh\ntrap '' TERM\nwhile true; do sleep 1; done\n", true);
        Database db(":memory:");
        const Game g = native(script);
        db.save(g);
        Launcher launcher(db, dir.filePath("logs"));
        launcher.setPollInterval(200);
        QSignalSpy finished(&launcher, &Launcher::finished);
        QCOMPARE(launcher.launch(g), QString());
        QTest::qWait(500);
        launcher.stop(g.id);
        QTest::qWait(300);
        launcher.stop(g.id); // chiederlo di nuovo lo forza
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    }
    void recoversAfterBeingClosed() {
        QTemporaryDir dir;
        const QString script = dir.filePath("long.sh");
        write(script, "#!/bin/sh\nexec sleep 30\n", true);
        Database db(":memory:");
        const Game g = native(script);
        Game ended = native("/bin/true");
        ended.id = "manual:ended";
        db.save(g);
        db.save(ended);
        {
            Launcher first(db, dir.filePath("logs"));
            QCOMPARE(first.launch(g), QString());
            QTest::qWait(300);
        }
        const qint64 s = db.startSession(ended.id, "no-such-marker", 1000);
        db.touchSession(s, 1600);
        Launcher second(db, dir.filePath("logs"));
        second.setPollInterval(200);
        second.recover();
        QVERIFY(second.isActive(g.id));
        QVERIFY(!second.isActive(ended.id));
        QCOMPARE(db.game(ended.id)->playSeconds, 600); // fino all'ultima volta che è stato visto
        second.stop(g.id);
        QTRY_VERIFY_WITH_TIMEOUT(!second.isActive(g.id), 12000);
    }
    void followsSteamGames() {
        // Uno Steam finto: passa la mano a un processo con la stessa riga di comando di quello vero.
        QTemporaryDir dir;
        const QString steam = dir.filePath("steam");
        write(steam, "#!/bin/sh\necho \"$@\" > '" + dir.filePath("asked").toUtf8() +
                     "'\n(sleep 1; sh -c 'sleep 2; :' reaper SteamLaunch AppId=990099 -- game) &\nsleep 6\n", true);
        Database db(":memory:");
        Game g;
        g.id = "steam:990099"; g.source = Source::Steam; g.sourceId = "990099"; g.kind = Kind::Steam; g.title = "S"; g.playSeconds = 60;
        db.save(g);
        Launcher launcher(db, dir.filePath("logs"));
        launcher.setPollInterval(200);
        launcher.context().steam = {{dir.path(), "Steam", {steam}}};
        QSignalSpy started(&launcher, &Launcher::started), finished(&launcher, &Launcher::finished);
        QCOMPARE(launcher.launch(g), QString());
        QCOMPARE(launcher.active().first().state, Launcher::State::Starting);
        QTRY_COMPARE_WITH_TIMEOUT(started.size(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 6000); // anche se Steam è ancora aperto
        QCOMPARE(db.game(g.id)->playSeconds, 60);            // le ore le conta Steam
        QCOMPARE(db.sessionsOf(g.id, 5).size(), 1);
        QFile asked(dir.filePath("asked"));
        QVERIFY(asked.open(QIODevice::ReadOnly));
        QCOMPARE(asked.readAll().trimmed(), QByteArray("-silent steam://rungameid/990099"));
    }
    void missingFileIsExplained() {
        Database db(":memory:");
        QTemporaryDir dir;
        Launcher launcher(db, dir.path());
        QVERIFY(launcher.launch(native("/media/gone/game")).contains("/media/gone/game"));
        QVERIFY(launcher.active().isEmpty());
    }

    void titles_data() {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("title");
        QTest::newRow("unity") << "/g/Hollow Knight/hollow_knight.exe" << "Hollow knight";
        QTest::newRow("generic") << "/g/Hollow Knight/bin/start.sh" << "Hollow Knight";
        QTest::newRow("appimage") << "/g/SuperTux-0.6.3-x86_64.AppImage" << "Super Tux";
        QTest::newRow("version") << "/g/Celeste_v1.4.0.0/game" << "Celeste";
        QTest::newRow("unreal") << "/g/MyGame/Binaries/Win64/MyGame-Win64-Shipping.exe" << "My Game";
        QTest::newRow("setup") << "/d/setup_stardew_valley_1.6.8.exe" << "Stardew valley";
        QTest::newRow("tags") << "/r/Mother 3 (Japan) [T-En].gba" << "Mother 3";
        QTest::newRow("number") << "/g/Portal 2/portal2.exe" << "Portal2";
        QTest::newRow("only tags") << "/r/(1).gba" << "(1)";
    }
    void titles() {
        QFETCH(QString, path);
        QFETCH(QString, title);
        QCOMPARE(titleFromPath(path), title);
    }
    void detectsFilesByContent() {
        QTemporaryDir dir;
        write(dir.filePath("noext"), kElf);
        write(dir.filePath("lib.so.1"), kElf);
        write(dir.filePath("a.exe"), kExe);
        write(dir.filePath("a.dll"), kExe);
        write(dir.filePath("s"), "#!/bin/sh\n");
        write(dir.filePath("r.GBA"), "rom");
        write(dir.filePath("t.txt"), "text");
        write(dir.filePath("e.exe"), "");
        QCOMPARE(detectFile(dir.filePath("noext")), FileType::Native);
        QCOMPARE(detectFile(dir.filePath("lib.so.1")), FileType::Unknown);
        QCOMPARE(detectFile(dir.filePath("a.exe")), FileType::Windows);
        QCOMPARE(detectFile(dir.filePath("a.dll")), FileType::Unknown);
        QCOMPARE(detectFile(dir.filePath("s")), FileType::Script);
        QCOMPARE(detectFile(dir.filePath("r.GBA")), FileType::Rom);
        QCOMPARE(detectFile(dir.filePath("t.txt")), FileType::Unknown);
        QCOMPARE(detectFile(dir.filePath("e.exe")), FileType::Unknown);
        QCOMPARE(detectFile(dir.path()), FileType::Unknown);
        QVERIFY(looksLikeInstaller("/x/setup_game.exe"));
        QVERIFY(looksLikeInstaller("/x/GameInstaller.msi"));
        QVERIFY(!looksLikeInstaller("/x/Setups of Doom.exe"));
    }
    void picksTheGameAmongHelpers() {
        QTemporaryDir dir;
        const QString root = dir.filePath("Games");
        write(root + "/Fun Run/UnityCrashHandler64.exe", kExe + QByteArray(4000000, 'x'));
        write(root + "/Fun Run/FunRun.exe", kExe);
        write(root + "/Fun Run/FunRun_Data/x.txt", "");
        write(root + "/Fun Run/unins000.exe", kExe);
        write(root + "/Fun Run/_Redist/vcredist_x64.exe", kExe);
        write(root + "/Linux One/start.sh", "#!/bin/sh\n", true);
        write(root + "/Linux One/data/engine.x86_64", kElf, true);
        write(root + "/Roms/a.gba", "r");
        write(root + "/Roms/b.gba", "r");
        write(root + "/Empty/readme.txt", "r");
        const auto found = scanGameFolder(root);
        QStringList names;
        for (const auto &c : found)
            names << QFileInfo(c.path).fileName() + '|' + c.title;
        QCOMPARE(names, (QStringList{"FunRun.exe|Fun Run", "start.sh|Linux One", "a.gba|A", "b.gba|B"}));
    }

    void readsIconOfWindowsProgram() {
        QImage picture(48, 48, QImage::Format_ARGB32);
        picture.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        picture.save(&buffer, "PNG");
        auto le16 = [](quint16 v) { v = qToLittleEndian(v); return QByteArray(reinterpret_cast<const char *>(&v), 2); };
        auto dir = [&](quint32 id, quint32 target, bool isDir) {
            return QByteArray(12, '\0') + le16(0) + le16(1) + le32(id) + le32(target | (isDir ? 0x80000000u : 0u));
        };
        // Una sezione all'indirizzo 0x1000, posizione 0x200 nel file, con un gruppo di icone e un'icona.
        QByteArray r = QByteArray(12, '\0') + le16(0) + le16(2) + le32(3) + le32(0x80000020u) + le32(14) + le32(0x80000060u);
        r += dir(1, 0x38, true) + dir(0, 0x50, false) + le32(0x1000 + 0xb8) + le32(quint32(png.size()));
        r = r.leftJustified(0x60, '\0') + dir(1, 0x78, true) + dir(0, 0x90, false) + le32(0x1000 + 0xa0) + le32(20);
        r = r.leftJustified(0xa0, '\0') + le16(0) + le16(1) + le16(1) + QByteArray("\x30\x30\0\0", 4) + le16(1) + le16(32) +
            le32(quint32(png.size())) + le16(1);
        r = r.leftJustified(0xb8, '\0') + png;
        QByteArray exe = QByteArray("MZ").leftJustified(0x3c, '\0') + le32(0x40) + "PE" + le16(0) + le16(0x8664) + le16(1) +
                         QByteArray(12, '\0') + le16(240) + le16(0) + le16(0x20b);
        exe = exe.leftJustified(0x58 + 112 + 16, '\0') + le32(0x1000) + le32(quint32(r.size()));
        exe = exe.leftJustified(0x58 + 240, '\0') + QByteArray(8, '\0') + le32(quint32(r.size())) + le32(0x1000) +
              le32(quint32(r.size())) + le32(0x200);
        exe = exe.leftJustified(0x200, '\0') + r;
        QTemporaryDir tmp;
        write(tmp.filePath("a.exe"), exe);
        const QImage icon = windowsProgramIcon(tmp.filePath("a.exe"));
        QCOMPARE(icon.size(), QSize(48, 48));
        QCOMPARE(icon.pixelColor(20, 20), QColor(Qt::red));
        for (int cut = 0; cut < exe.size(); cut += 7) { // scaricamenti interrotti
            write(tmp.filePath("b.exe"), exe.left(cut));
            windowsProgramIcon(tmp.filePath("b.exe"));
        }
    }

    void themesAreCheckedAndSaved() {
        QTemporaryDir user;
        ThemeStore store(QStringLiteral(SOURCE_DIR "/themes"), user.path());
        QVERIFY(store.all().size() >= 5);
        QCOMPARE(store.all().first().id, QStringLiteral("grafite"));
        for (const auto &t : store.all()) { // ogni tema incluso deve essere leggibile
            QVERIFY2(contrast(t.colors["text"], t.colors["background"]) >= 7, qPrintable(t.id));
            QVERIFY2(contrast(t.colors["text"], t.colors["raised"]) >= 4.5, qPrintable(t.id));
            QVERIFY2(contrast(t.colors["muted"], t.colors["background"]) >= 4.5, qPrintable(t.id));
            QVERIFY2(contrast(t.colors["muted"], t.colors["surface"]) >= 4.5, qPrintable(t.id));
            QVERIFY2(contrast(t.colors["accentText"], t.colors["accent"]) >= 4.5, qPrintable(t.id));
        }
        Theme mine = store.byId("grafite");
        mine.name = "Grafite";
        mine.radius = 12;
        const auto id = store.save(mine);
        QVERIFY(id && *id != "grafite"); // un tema incluso non viene mai sovrascritto
        QCOMPARE(store.byId(*id).radius, 12);
        QVERIFY(!store.remove("grafite"));
        QVERIFY(store.remove(*id));
        QCOMPARE(store.byId("no such theme").id, QStringLiteral("grafite"));

        QVERIFY(!parseTheme("{"));
        QVERIFY(!parseTheme("{\"name\":\"x\"}"));
        const auto odd = parseTheme(R"({"name":"x","colors":{"text":"nonsense"},"radius":999,"fontScale":-4})");
        QVERIFY(odd);
        QVERIFY(odd->colors["text"].isValid());
        QCOMPARE(odd->radius, 24);
        QCOMPARE(odd->fontScale, 0.8);
        QCOMPARE(int(contrast(Qt::black, Qt::white)), 21);
    }

    void translationsHavePlurals() {
        QTemporaryDir dir;
        write(dir.filePath("xx.json"), R"j({"Play":"Gioca","%n game(s)":{"one":"%n gioco","other":"%n giochi"}})j");
        JsonTranslator t;
        QVERIFY(t.loadJson(dir.filePath("xx.json")));
        QCOMPARE(t.translate("Any", "Play", nullptr, -1), QStringLiteral("Gioca"));
        QCOMPARE(t.translate("Any", "%n game(s)", nullptr, 1), QStringLiteral("%n gioco"));
        QCOMPARE(t.translate("Any", "%n game(s)", nullptr, 0), QStringLiteral("%n giochi"));
        QVERIFY(t.translate("Any", "Unknown", nullptr, -1).isNull());
        write(dir.filePath("fr.json"), R"j({"%n game(s)":{"one":"%n jeu","other":"%n jeux"}})j");
        QVERIFY(t.loadJson(dir.filePath("fr.json")));
        QCOMPARE(t.translate("Any", "%n game(s)", nullptr, 0), QStringLiteral("%n jeu"));
        QCOMPARE(t.translate("Any", "%n game(s)", nullptr, 2), QStringLiteral("%n jeux"));
        write(dir.filePath("bad.json"), "{");
        QVERIFY(!t.loadJson(dir.filePath("bad.json")));
    }

    void readsStoreAnswers() {
        QCOMPARE(Artwork::parseSearch(R"({"total":1,"items":[{"type":"app","id":504230},{"id":"x"}]})"), QStringList{"504230"});
        QVERIFY(Artwork::parseSearch("<html>").isEmpty());
        const auto m = Artwork::parseItems(
            R"({"response":{"store_items":[{"appid":504230,"name":"Celeste","assets":{"asset_url_format":"steam/apps/504230/${FILENAME}?t=1",
            "library_capsule":"library_600x900.jpg","library_hero":"library_hero.jpg"}},{"appid":2,"name":"No art"}]}})");
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].coverUrl,
                 QStringLiteral("https://shared.steamstatic.com/store_item_assets/steam/apps/504230/library_600x900.jpg?t=1"));
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "core_tests.moc"
