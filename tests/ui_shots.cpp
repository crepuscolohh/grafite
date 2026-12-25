// Apre l'interfaccia vera su una libreria finta, la usa e ne salva le schermate.
// Fallisce se il QML dà avvisi o se un'azione non ha l'effetto atteso.
#include "ui_common.h"

int main(int argc, char **argv) {
    QTemporaryDir tmp;
    isolate(tmp);
    QApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : tmp.filePath("shots");
    QDir().mkpath(out);

    const QString steam = tmp.path() + "/.steam/debian-installation";
    write(steam + "/steamapps/libraryfolders.vdf", "\"libraryfolders\" { \"0\" { \"path\" \"" + steam.toUtf8() + "\" } }");
    const struct { int id; const char *name; QColor a, b; int minutes; int flags; } games[] = {
        {101, "Aurora Drift", QColor("#12355b"), QColor("#e07a5f"), 2310, 4}, {102, "Cinder Vale", QColor("#5f0f40"), QColor("#fb8b24"), 640, 4},
        {103, "Deep Harbor", QColor("#073b4c"), QColor("#06d6a0"), 95, 4},    {104, "Echoes of Iron", QColor("#2b2d42"), QColor("#8d99ae"), 0, 0},
        {105, "Foxglove", QColor("#386641"), QColor("#a7c957"), 5400, 4},     {106, "Glass Meridian", QColor("#3a0ca3"), QColor("#4cc9f0"), 12, 4},
        {107, "Hollow Choir", QColor("#6a040f"), QColor("#ffba08"), 330, 0}};
    QByteArray play;
    int n = 0;
    for (const auto &g : games) {
        const QByteArray id = QByteArray::number(g.id);
        write(steam + "/steamapps/appmanifest_" + id + ".acf", "\"AppState\" { \"appid\" \"" + id + "\" \"name\" \"" + g.name +
              "\" \"StateFlags\" \"" + QByteArray::number(g.flags) + "\" \"installdir\" \"x\" \"SizeOnDisk\" \"" + QByteArray::number(qint64(g.id) * 91000000) + "\" }");
        picture(steam + "/appcache/librarycache/" + id + "/library_600x900.jpg", {600, 900}, g.a, g.b);
        picture(steam + "/appcache/librarycache/" + id + "/library_hero.jpg", {1920, 620}, g.a, g.b);
        play += "\"" + id + "\" { \"LastPlayed\" \"" + QByteArray::number(QDateTime::currentSecsSinceEpoch() - 90000 * ++n) + "\" \"Playtime\" \"" + QByteArray::number(g.minutes) + "\" } ";
    }
    write(steam + "/userdata/1/config/localconfig.vdf", "\"UserLocalConfigStore\" { \"Software\" { \"Valve\" { \"Steam\" { \"apps\" { " + play + "} } } } }");
    for (const char *name : {"Mahjong", "Editor di livelli"})
        write(tmp.path() + "/system/applications/" + QByteArray(name).left(3) + ".desktop",
              QByteArray("[Desktop Entry]\nType=Application\nCategories=Game;\nExec=true\nName=") + name + "\n");
    write(tmp.path() + "/Giochi/Notte & Nebbia/start.sh", "#!/bin/sh\necho avviato\nexec sleep 60\n", true);
    write(tmp.path() + "/Giochi/setup_vecchio_gioco.exe", QByteArray("MZ") + QByteArray(100, '\0'));

    {
        Application grafite(tmp.path() + "/data", tmp.path());
        check(grafite.load(), "la finestra si apre");
        if (!grafite.window()) { for (const auto &w : warnings) std::cout << w.toStdString() << '\n'; return 1; }
        auto *w = grafite.window();
        QWindow *win = w;
        auto &c = grafite.controller();
        auto shot = [&](const char *name) { wait(350); w->grabWindow().save(out + '/' + name + ".png"); };
        auto call = [&](const char *f, const QVariant &a = {}) { a.isValid() ? QMetaObject::invokeMethod(w, f, Q_ARG(QVariant, a)) : QMetaObject::invokeMethod(w, f); };
        c.setPollInterval(250);
        c.setMenuDirs({tmp.path() + "/system/applications"});
        check(c.settings()["language"] == "en", "al primo avvio si parte in inglese");
        c.setSetting("language", "it");
        w->resize(1280, 820);
        auto *welcome = findItem(w->contentItem(), [](QQuickItem *i) { return i->property("onlineArt").isValid() && i->property("step").isValid(); });
        check(welcome, "al primo avvio parte la configurazione guidata");
        shot("01-benvenuto");
        bool detected = false;
        QObject::connect(&c, &Controller::detected, &app, [&](const QVariantMap &f) {
            std::cout << "      trovati: " << f["ready"].toInt() << " pronti, " << f["before"].toInt() << " non installati, " << f["menu"].toList().size() << " nel menu" << std::endl;
            detected = f["ready"].toInt() == 5 && f["menu"].toList().size() == 2; });
        grafite.start();
        check(until([&] { return detected; }), "trova 5 giochi Steam pronti e 2 nel menu");
        if (welcome) welcome->setProperty("step", 1);
        shot("02-giochi-trovati");
        c.finishWelcome(true, {"Mah.desktop"}, false);
        check(!c.firstRun() && c.counts()["all"].toInt() == 8, "in libreria ci sono 8 giochi, senza quello escluso");

        const auto found = c.inspect({QUrl::fromLocalFile(tmp.path() + "/Giochi/Notte & Nebbia")});
        check(found.size() == 1 && found[0].toMap()["title"] == "Notte & Nebbia", "riconosce una cartella trascinata");
        c.add(found);
        const QString mine = c.currentId();
        check(mine.startsWith("manual:"), "il gioco aggiunto diventa quello corrente");
        c.createCollection("Da finire", "steam:102");
        c.createCollection("Con gli amici");
        c.setInCollection("steam:103", c.collections()[1].toMap()["id"].toLongLong(), true);
        c.update("steam:105", "favorite", true);
        call("openLibrary");
        shot("03-libreria");
        const QPoint firstCover(236 + 28 + 60, 400);
        QTest::mouseClick(win, Qt::LeftButton, {}, firstCover);
        check(until([&] { return w->property("page") == "game" && c.current()["title"] == "Aurora Drift"; }), "un clic sulla copertina apre il gioco");
        QTest::keyClick(win, Qt::Key_Escape);
        check(until([&] { return w->property("page") == "library"; }), "Esc torna alla libreria");
        QTest::mouseClick(win, Qt::RightButton, {}, firstCover);
        shot("14-menu");
        QTest::keyClick(win, Qt::Key_Escape);
        wait(200);
        check(w->property("page") == "library", "Esc chiude solo il menu");
        QTest::keyClick(win, Qt::Key_Return);
        check(until([&] { return w->property("page") == "game"; }), "Invio apre il gioco selezionato");
        QTest::keyClick(win, Qt::Key_Escape);
        QTest::keyClick(win, Qt::Key_F, Qt::ControlModifier);
        for (const char key : {'f', 'o', 'x', 'g'}) QTest::keyClick(win, key);
        check(until([&] { return c.filter()->count() == 1; }), "Ctrl+F e la tastiera cercano nella libreria");
        QTest::keyClick(win, Qt::Key_Escape);
        check(until([&] { return c.filter()->count() == 9; }), "Esc svuota la ricerca");
        c.filter()->setSearch("holl cho");
        check(c.filter()->count() == 1, "la ricerca trova parole incomplete");
        c.filter()->setSearch({});
        c.setSetting("view", "list");
        shot("04-elenco");
        c.setSetting("view", "grid");

        c.play(mine);
        check(until([&] { return c.active().size() == 1; }), "avvia un gioco aggiunto a mano");
        call("openGame", "steam:101");
        shot("05-gioco");
        call("openGame", mine);
        c.stop(mine);
        check(until([&] { return c.active().isEmpty(); }, 15000), "ferma il gioco");
        check(c.log(mine) == "avviato\n", "conserva il registro del gioco");
        auto tabs = [&](int i) {
            if (auto *q = findItem(w->contentItem(), [](QQuickItem *t) { return t->property("names").toList().size() >= 3; })) q->setProperty("index", i < 0 ? q->property("names").toList().size() - 1 : i);
        };
        tabs(1);
        shot("06-avvio");
        c.update(mine, "title", "Notte e Nebbia");
        tabs(-1);
        shot("07-aspetto");
        tabs(0);

        w->setProperty("page", "settings");
        shot("08-impostazioni");
        grafite.theme().select("carta");
        shot("09-tema-chiaro");
        grafite.theme().select("ardesia");
        grafite.theme().edit();
        grafite.theme().setColor("accent", "#ffcf70");
        grafite.theme().set("radius", 16);
        w->setProperty("page", "library");
        shot("10-editor-temi");
        check(grafite.theme().saveEdit("Notte d'oro") && grafite.theme().name() == "Notte d'oro", "salva un tema personale");
        grafite.theme().select("grafite");
        w->resize(900, 600);
        shot("11-finestra-minima");
        w->resize(1280, 820);
        call("addGame");
        shot("12-aggiungi");
        c.setSetting("language", "en");
        shot("13-inglese");
        c.remove(mine, false);
        check(c.counts()["source:2"].toInt() == 0, "toglie un gioco dalla libreria");
    }
    {
        Application again(tmp.path() + "/data", tmp.path());
        check(!again.controller().firstRun() && again.controller().counts()["all"].toInt() == 8 && again.theme().currentId() == "grafite",
              "alla riapertura ritrova libreria e impostazioni");
    }
    return conclude();
}
