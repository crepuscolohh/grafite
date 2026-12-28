// Le funzioni della 0.5.0, usate dall'interfaccia vera: filtri, selezione, informazioni, giochi gratis, Proton,
// componenti, altri launcher, spazio, tema della notte. Ogni sito è finto e sta su questo computer.
#include "fake_web.h"
#include "ui_common.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMenu>
#include <QProcess>
#include <QtEndian>

static QQuickWindow *current = nullptr;
static QString shots;
static const QStringList *asked = nullptr;
static void step(bool ok, const char *what) {
    check(ok, what);
    if (ok) return;
    if (current) current->grabWindow().save(shots + "/fallito-novita.png");
    if (asked) std::cout << asked->mid(qMax<qsizetype>(0, asked->size() - 8)).join('\n').toStdString() << std::endl;
    for (const auto &m : warnings) std::cout << m.toStdString() << std::endl;
    std::_Exit(1);
}
static QQuickItem *findTop(QQuickItem *from, const std::function<bool(QQuickItem *)> &wanted) {
    const auto children = from->childItems();
    for (auto it = children.crbegin(); it != children.crend(); ++it)
        if (auto *found = findTop(*it, wanted)) return found;
    return wanted(from) ? from : nullptr;
}
static QByteArray json(const QJsonObject &o) { return QJsonDocument(o).toJson(); }
static QByteArray vdf(char type, const char *key, const QByteArray &rest) { return QByteArray(1, type) + key + '\0' + rest; }
static QByteArray number(qint32 n) { QByteArray b(4, '\0'); qToLittleEndian(n, b.data()); return b; }

int main(int argc, char **argv) {
    QTemporaryDir tmp;
    isolate(tmp);
    QApplication app(argc, argv);
    shots = argc > 1 ? QString::fromLocal8Bit(argv[1]) : tmp.filePath("shots");
    QDir().mkpath(shots);
    const QString home = tmp.path();
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    // ------------------------------------------------ un computer inventato
    QDir().mkpath(home + "/.local/share"); // dove sta il cestino
    write(home + "/g/gioco.sh", "#!/bin/sh\nexec sleep 60\n", true);
    write(home + "/g/faro/faro.exe", QByteArray("MZ") + QByteArray(400000, '\0'));
    write(home + "/altrove/vela.exe", QByteArray("MZ") + QByteArray(200, '\0'));
    write(home + "/data/prefixes/manual_sparito/drive_c/salvataggi/uno.sav", QByteArray(3000000, 's'));
    write(home + "/data/prefixes/manual_faro/drive_c/a", "a");
    write(home + "/data/prefixes/manual_faro/winetricks.log", "corefonts\n");
    // Heroic, con un gioco aggiunto a mano
    write(home + "/.config/heroic/sideload_apps/library.json", json({{"games", QJsonArray{
        QJsonObject{{"app_name", "v1"}, {"title", "Vela Bianca"}, {"install", QJsonObject{{"executable", home + "/altrove/vela.exe"}, {"platform", "Windows"}}}},
        QJsonObject{{"app_name", "v2"}, {"title", "Faro Doppio"}, {"install", QJsonObject{{"executable", home + "/g/faro/faro.exe"}, {"platform", "Windows"}}}}}}}));
    write(home + "/.config/heroic/store/timestamp.json", R"({"v1":{"totalPlayed":90}})");
    // Steam, con un gioco e i suoi obiettivi
    const QString steam = home + "/.steam/debian-installation";
    write(steam + "/steamapps/libraryfolders.vdf", "\"libraryfolders\" { \"0\" { \"path\" \"" + steam.toUtf8() + "\" \"apps\" { \"77\" \"1\" } } }");
    write(steam + "/steamapps/appmanifest_77.acf", "\"AppState\" { \"appid\" \"77\" \"name\" \"Nordlicht\" \"StateFlags\" \"4\" \"installdir\" \"Nordlicht\" \"SizeOnDisk\" \"9000000000\" }");
    QDir().mkpath(steam + "/steamapps/common/Nordlicht");
    auto goal = [](const char *bit, const char *name, const char *about, const char *hidden) {
        return vdf(0, bit, vdf(0, "display", vdf(0, "name", vdf(1, "italian", QByteArray(name) + '\0') + '\x08') + vdf(0, "desc", vdf(1, "italian", QByteArray(about) + '\0') + '\x08') + vdf(1, "hidden", QByteArray(hidden) + '\0') + '\x08') + '\x08');
    };
    write(steam + "/appcache/stats/UserGameStatsSchema_77.bin", vdf(0, "77", vdf(0, "stats", vdf(0, "1", vdf(1, "type", QByteArray("ACHIEVEMENTS") + '\0') +
          vdf(0, "bits", goal("0", "Prima luce", "Accendi il faro.", "0") + goal("1", "Alta marea", "Aspetta la notte.", "0") + goal("2", "Il custode", "Era lui.", "1") + '\x08') + '\x08') + '\x08') + '\x08') + '\x08');
    write(steam + "/appcache/stats/UserGameStats_5_77.bin", vdf(0, "cache", vdf(0, "1", vdf(2, "data", number(1)) + vdf(0, "AchievementTimes", vdf(2, "0", number(1700000000)) + '\x08') + '\x08') + '\x08') + '\x08');
    {
        QDir().mkpath(home + "/data");
        Database db(home + "/data/library.db");
        for (const auto &[key, value] : {std::pair{"welcomed", "1"}, {"language", "it"}, {"useMenu", "0"}, {"theme", "grafite"}})
            db.setSetting(key, value);
        int n = 0;
        for (const char *name : {"Faro", "Notte Lunga", "Cinder Vale", "Cobalt Run", "Deep Harbor", "Lantern Road", "Mistral"}) {
            Game g;
            g.id = "manual:" + QString(name).remove(' ').toLower();
            g.title = name;
            g.kind = n ? Kind::Native : Kind::Windows;
            g.program = home + (n ? "/g/gioco.sh" : "/g/faro/faro.exe");
            g.cover = home + "/data/art/" + QString::number(n) + ".jpg";
            const QColor a = QColor::fromHsv((200 + n * 47) % 360, 120, 90);
            picture(g.cover, {600, 900}, a, a.lighter(230));
            g.addedAt = now - 40 * 86400 + n;
            g.lastPlayed = n % 2 ? now - n * 86400 : 0;
            g.playSeconds = n % 2 ? n * 5000 : 0;
            db.save(g);
            ++n;
        }
    }

    // ------------------------------------------------ una rete inventata
    FakeWeb web;
    asked = &web.asked;
    const QString shop = "store.steampowered.com/api/", api = "api.steampowered.com/";
    web.pages[shop + "storesearch/"] = R"({"total":0,"items":[]})";
    web.pages[shop + "storesearch/?term=Faro"] = R"({"items":[{"id":501},{"id":502}]})";
    web.pages[api + "IStoreBrowseService/GetItems/v1/"] = R"({"response":{"store_items":[{"appid":501,"success":1,"name":"Faro 2","assets":{"asset_url_format":"steam/apps/501/${FILENAME}","library_capsule":"a.jpg"}},{"appid":502,"success":1,"name":"FARO","assets":{"asset_url_format":"steam/apps/502/${FILENAME}","library_capsule":"a.jpg"}}]}})";
    for (const auto &[id, name, genre] : {std::tuple{"502", "Faro", "25"}, {"77", "Nordlicht", "3"}}) {
        web.pages[shop + "appdetails?appids=" + id + "&"] = json({{id, QJsonObject{{"success", true}, {"data", QJsonObject{{"name", name}, {"short_description", "Un guardiano, un'isola e una lanterna che non deve spegnersi. Di notte il mare porta visite."},
            {"developers", QJsonArray{"Studio Lanterna"}}, {"genres", QJsonArray{QJsonObject{{"id", genre}}, QJsonObject{{"id", "23"}}}}, {"release_date", QJsonObject{{"date", "4 mar 2024"}}}, {"metacritic", QJsonObject{{"score", 84}}}, {"controller_support", "full"}}}}}});
        web.pages["www.protondb.com/api/v1/reports/summaries/" + QString(id) + ".json"] = R"({"tier":"gold"})";
    }
    web.pages[api + "ISteamNews/GetNewsForApp/v2/"] = R"({"appnews":{"newsitems":[{"title":"Aggiornamento d'inverno: nuove rotte","url":"https://notizie.it/uno","date":1795000000},{"title":"Il diario degli sviluppatori","url":"https://notizie.it/due","date":1790000000}]}})";
    auto offer = [&](const char *title, const char *list, qint64 from, qint64 until) {
        auto iso = [](qint64 t) { return QDateTime::fromSecsSinceEpoch(t, Qt::UTC).toString("yyyy-MM-ddTHH:mm:ss.000Z"); };
        return QJsonObject{{"id", title}, {"title", title}, {"keyImages", QJsonArray{QJsonObject{{"type", "OfferImageWide"}, {"url", web.url() + "/img/" + QString(title).remove(' ') + ".jpg"}}}},
            {"catalogNs", QJsonObject{{"mappings", QJsonArray{QJsonObject{{"pageSlug", QString(title).toLower().replace(' ', '-')}}}}}},
            {"promotions", QJsonObject{{list, QJsonArray{QJsonObject{{"promotionalOffers", QJsonArray{QJsonObject{{"startDate", iso(from)}, {"endDate", iso(until)}, {"discountSetting", QJsonObject{{"discountPercentage", 0}}}}}}}}}}}};
    };
    int hue = 20;
    for (const char *name : {"OrtoSegreto", "TrenoDelleSei", "Marea"}) {
        picture(tmp.filePath("img.jpg"), {640, 360}, QColor::fromHsv(hue, 130, 80), QColor::fromHsv(hue + 30, 120, 200));
        QFile f(tmp.filePath("img.jpg"));
        if (f.open(QIODevice::ReadOnly)) web.pages[QString("img/") + name + ".jpg"] = f.readAll();
        hue += 110;
    }
    web.pages["store-site-backend-static.ak.epicgames.com/freeGamesPromotions"] = json({{"data", QJsonObject{{"Catalog", QJsonObject{{"searchStore", QJsonObject{{"elements", QJsonArray{
        offer("Orto Segreto", "promotionalOffers", now - 86400, now + 4 * 86400), offer("Treno Delle Sei", "promotionalOffers", now - 86400, now + 4 * 86400), offer("Marea", "upcomingPromotionalOffers", now + 4 * 86400, now + 11 * 86400)}}}}}}}}});
    // Una versione di Proton inventata, vera quanto basta
    write(home + "/src/GE-Proton99-1/proton", "#!/bin/sh\necho finto\n", true);
    write(home + "/src/GE-Proton99-1/files/dati", QByteArray(200000, 'p'));
    QProcess::execute("tar", {"-czf", home + "/p.tar.gz", "-C", home + "/src", "GE-Proton99-1"});
    QFile packed(home + "/p.tar.gz");
    if (packed.open(QIODevice::ReadOnly)) web.pages["g.it/p"] = packed.readAll();
    const QString good = QString::fromLatin1(QCryptographicHash::hash(web.pages["g.it/p"], QCryptographicHash::Sha256).toHex());
    auto release = [&](const char *name, const QString &hash) {
        const QString cpu = QSysInfo::currentCpuArchitecture() == "arm64" ? "aarch64" : "x86_64";
        return QJsonObject{{"tag_name", name}, {"published_at", "2030-01-02T00:00:00Z"}, {"assets", QJsonArray{QJsonObject{{"name", name + ("-" + cpu + ".tar.gz")}, {"size", web.pages["g.it/p"].size()}, {"browser_download_url", "https://g.it/p"}, {"digest", "sha256:" + hash}}}}};
    };
    web.pages["api.github.com/repos/GloriousEggroll/proton-ge-custom/releases"] = QJsonDocument(QJsonArray{release("GE-Proton99-1", good), release("GE-Proton98-9", QString(64, 'a'))}).toJson();
    web.pages["api.github.com/repos/crepuscolohh/grafite/releases/latest"] = R"({"tag_name":"v99.0.0","name":"Grafite v99.0.0","html_url":"https://github.com/x"})";

    // ------------------------------------------------ mani
    QList<QUrl> opened;
    auto open = [&](Application &grafite) {
        auto &c = grafite.controller();
        c.setPollInterval(100);
        c.setMenuDirs({home + "/niente"});
        c.artwork().setServer(web.url());
        grafite.discover().fetcher().setServer(web.url());
        grafite.discover().setOpener([&](const QUrl &url) { opened << url; });
        grafite.discover().setPace(30);
        grafite.toolbox().fetcher().setServer(web.url());
        const bool ok = grafite.load();
        current = grafite.window();
        if (ok) { current->resize(1280, 820); current->requestActivate(); }
        grafite.start();
        return ok;
    };
    auto button = [](const QString &text) {
        return findTop(current->contentItem(), [&](QQuickItem *i) {
            return i->isVisible() && i->isEnabled() && i->metaObject()->indexOfSignal("clicked()") >= 0 && (i->property("text").toString() == text || (i->property("text").toString().isEmpty() && i->property("tip").toString() == text));
        });
    };
    auto label = [](const QString &part) { return findTop(current->contentItem(), [&](QQuickItem *i) { return i->isVisible() && i->inherits("QQuickText") && i->property("text").toString().contains(part); }); };
    auto see = [&](const char *part) { return until([&] { return label(QString::fromUtf8(part)) != nullptr; }, 5000); };
    auto press = [&](QQuickItem *b, Qt::KeyboardModifiers m = {}) {
        wait(60);
        const qreal below = b->mapToScene({0, b->height()}).y() - current->height() + 12;
        for (auto *up = b->parentItem(); up && below > 0; up = up->parentItem())
            if (up->property("contentY").isValid()) { up->setProperty("contentY", up->property("contentY").toReal() + below); wait(60); break; }
        QTest::mouseClick(static_cast<QWindow *>(current), Qt::LeftButton, m, b->mapToScene({b->width() / 2, b->height() / 2}).toPoint());
        wait(40);
    };
    auto click = [&](const char *text) {
        QQuickItem *b = nullptr;
        if (!until([&] { return (b = button(QString::fromUtf8(text))); }, 4000)) step(false, (QByteArray("c'è il pulsante ") + text).constData());
        press(b);
    };
    auto shot = [&](const char *name) { wait(350); current->grabWindow().save(shots + '/' + name + ".png"); };
    auto page = [&](const char *name) { current->setProperty("page", name); wait(60); };
    auto game = [&](const char *id) { QMetaObject::invokeMethod(current, "openGame", Q_ARG(QVariant, QVariant(QLatin1String(id)))); wait(80); };
    auto tab = [&](int n) { if (auto *t = findItem(current->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("names").toList().size() >= 3 && i->property("index").isValid(); })) t->setProperty("index", n < 0 ? t->property("names").toList().size() - 1 : n); wait(60); };
    auto noDialog = [&] { return until([&] { return !findItem(current->contentItem(), [](QQuickItem *i) { return i->inherits("QQuickPopupItem") && i->isVisible(); }); }, 2000); };

    {
        Application grafite(home + "/data", home);
        step(open(grafite), "la finestra si apre");
        auto &c = grafite.controller();
        auto &d = grafite.discover();
        auto &t = grafite.toolbox();
        step(until([&] { return c.library().find("steam:77") != nullptr; }), "trova il gioco di Steam");
        step(web.asked.isEmpty(), "appena aperto non chiede niente in rete");

        // ---------------- stato, voto, informazioni
        game("manual:faro");
        step(see("Nessuno stato") && web.asked.isEmpty(), "aprire un gioco non manda niente, se non lo si è chiesto");
        if (auto *stars = findItem(current->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->inherits("QQuickRow") && i->property("rating").isValid(); })) press(stars->childItems()[3]);
        step(c.database().game("manual:faro")->rating == 4, "quattro stelle con un clic");
        c.update("manual:faro", "status", 2);
        click("Cerca informazioni e notizie");
        step(see("Un guardiano, un'isola") && see("Studio Lanterna") && see("Oro") && see("Aggiornamento d'inverno"), "trova descrizione, autori, giudizio di ProtonDB e notizie");
        step(c.database().game("manual:faro")->info["appId"].toString() == "502", "solo dal gioco con lo stesso identico nome");
        shot("80-informazioni");
        press(label("Aggiornamento d'inverno"));
        step(opened.size() == 1 && opened[0].toString() == "https://notizie.it/uno", "una notizia si apre nel browser");
        d.openPage(QUrl("file:///etc/passwd"));
        step(opened.size() == 1, "e niente che non sia una pagina web");
        game("steam:77");
        step(see("1 di 3") && see("Prima luce") && see("Obiettivo nascosto") && !label("Era lui"), "mostra gli obiettivi di Steam, senza svelare quelli nascosti");
        shot("81-obiettivi");
        c.setSetting("onlineInfo", true);
        game("manual:faro");
        web.asked.clear();
        game("steam:77");
        step(until([&] { return d.facts()["known"].toBool(); }) && !web.asked.isEmpty(), "con l'opzione attiva le cerca da solo, aprendo un gioco");
        web.asked.clear();
        d.lookForAll();
        step(until([&] { return d.unknown() == 0 && d.lookingLeft() == 0; }), "o per tutta la libreria");
        step(c.database().game("manual:mistral")->info["missing"].toBool(), "e ricorda quelli che il catalogo non conosce");

        // ---------------- filtri e selezione
        page("library");
        click("Filtra");
        step(see("Genere"), "si aprono i filtri");
        c.filter()->setProperty("facets", QVariantMap{{"genre", "25"}, {"status", 2}});
        step(c.filter()->rowCount() == 1, "due condizioni insieme lasciano un gioco");
        shot("82-filtri");
        click("Svuota");
        step(until([&] { return c.filter()->rowCount() == 8; }), "«Svuota» li rimette tutti");
        click("Fatto");
        noDialog();
        auto cover = [&](const char *title) { return findTop(current->contentItem(), [&](QQuickItem *i) { return i->isVisible() && i->property("gameId").isValid() && i->property("title").toString() == QLatin1String(title); }); };
        press(cover("Mistral"), Qt::ControlModifier);
        press(cover("Cobalt Run"));
        step(see("2 selezionati"), "Ctrl e clic sceglie, e poi basta un clic");
        shot("83-selezione");
        click("Imposta lo stato");
        press(label("Finito"));
        step(until([&] { return c.database().game("manual:mistral")->status == Status::Finished && c.database().game("manual:cobaltrun")->status == Status::Finished; }), "lo stato cambia a tutti e due");
        step(c.database().game("manual:notte lunga") == std::nullopt || c.database().game("manual:nottelunga")->status == Status::None, "e a nessun altro");
        noDialog();
        QTest::keyClick(static_cast<QWindow *>(current), Qt::Key_Escape);
        step(until([&] { return !label("selezionati"); }), "Esc smette di scegliere");

        // ---------------- giochi gratis
        page("free");
        step(see("Orto Segreto") && see("Treno Delle Sei") && see("In arrivo") && see("Marea"), "i giochi gratis di oggi e i prossimi");
        wait(300);
        shot("84-giochi-gratis");
        click("Prendilo su Epic");
        step(opened.size() == 2 && opened[1].toString().startsWith("https://store.epicgames.com/p/"), "si prendono sul sito");

        // ---------------- Proton
        page("settings");
        click("Versioni di Proton…");
        click("Vedi le ultime versioni");
        step(see("GE-Proton99-1") && see("GE-Proton98-9"), "elenca le versioni da scaricare");
        shot("85-proton");
        t.download("GE-Proton98-9");
        step(see("non è quello pubblicato") && !QFileInfo::exists(t.property("x").toString() + home + "/data/runners/GE-Proton98-9"), "un file diverso da quello pubblicato viene buttato");
        click("Chiudi");
        until([&] { return t.job().isEmpty(); });
        t.download("GE-Proton99-1");
        step(until([&] { return t.protons().size() == 1; }) && QFileInfo::exists(home + "/data/runners/GE-Proton99-1/proton"), "quello giusto si installa");
        step(until([&] { for (const auto &r : c.runners()) if (r.toMap()["name"] == "GE-Proton99-1") return true; return false; }), "e si può scegliere");
        const QString runner = "proton:" + QFileInfo(home + "/data/runners/GE-Proton99-1").canonicalFilePath();
        c.update("manual:faro", "runner", runner);
        step(until([&] { return t.protons()[0].toMap()["used"].toInt() == 1; }), "dice quanti giochi la usano");
        t.removeProton("GE-Proton99-1");
        step(until([&] { return t.protons().isEmpty(); }) && c.database().game("manual:faro")->runner.isEmpty(), "togliendola, il gioco torna alla versione predefinita");
        for (int i = 0; i < 3; ++i) if (auto *b = button("Chiudi")) press(b);
        noDialog();

        // ---------------- componenti e avvio
        game("manual:faro");
        tab(1);
        step(see("Limite di fotogrammi") && see("Prima e dopo il gioco"), "nella scheda Avvio ci sono le opzioni nuove");
        shot("86-avvio");
        click("Aggiungi componenti…");
        step(see("vcrun2022") && see("Aggiunto"), "elenca i componenti di Windows, e quelli che ci sono già");
        shot("87-componenti");
        click("Chiudi");
        noDialog();

        // ---------------- altri launcher
        page("settings");
        click("Da un altro launcher…");
        step(see("Vela Bianca") && see("Già nella libreria"), "trova i giochi di Heroic, e riconosce quello che c'è già");
        shot("88-importazione");
        click("Aggiungi il gioco");
        step(until([&] { for (const auto &g : c.library().games()) if (g.title == "Vela Bianca") return g.playSeconds == 5400 && g.kind == Kind::Windows; return false; }), "lo aggiunge con le sue ore");
        noDialog();

        // ---------------- spazio
        page("storage");
        step(until([&] { return !t.measuring() && !t.storage().isEmpty(); }) && see("manual_sparito"), "trova i file di Windows di un gioco che non c'è più");
        step(t.storage()["leftovers"].toList().size() == 1 && see("Nordlicht"), "solo quelli, e i giochi più grandi");
        shot("89-spazio");
        const QString lost = home + "/data/prefixes/manual_sparito";
        t.trashLeftover(home + "/data/prefixes/manual_faro");
        t.trashLeftover(home + "/g");
        step(QFileInfo::exists(home + "/data/prefixes/manual_faro") && QFileInfo::exists(home + "/g"), "ciò che serve non si butta, nemmeno per errore");
        until([&] { return !t.measuring(); });
        click("Sposta nel cestino");
        step(see("Spostare nel cestino") && QFileInfo::exists(lost), "prima chiede");
        press(findTop(current->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("primary").toBool() && i->property("text").toString() == "Sposta nel cestino"; }));
        step(until([&] { return !QFileInfo::exists(lost); }) && QFileInfo::exists(home + "/.local/share/Trash/files/manual_sparito/drive_c/salvataggi/uno.sav"), "e li mette nel cestino, da dove si possono riprendere");
        noDialog();

        // ---------------- due negozi, un gioco
        Game twin = *c.library().find("manual:mistral");
        twin.id = "gog:9";
        twin.source = Source::Gog;
        twin.availability = Availability::NotInstalled;
        c.database().save(twin);
        c.refresh();
        const int all = c.filter()->rowCount();
        c.setSetting("mergeTwins", true);
        step(c.filter()->rowCount() == all - 1 && c.counts()["all"].toInt() == all - 1, "lo stesso gioco in due negozi si vede una volta sola");
        game("manual:mistral");
        tab(0);
        step(see("Anche su GOG"), "e la sua pagina dice dove altro è");
        c.setSetting("mergeTwins", false);

        // ---------------- notte
        c.setSetting("nightTheme", "nero");
        c.setSetting("nightFrom", "20:00");
        c.setSetting("nightTo", "07:00");
        grafite.dress(QTime(21, 0));
        step(grafite.theme().currentId() == "nero", "di sera arriva il tema della notte");
        grafite.theme().select("prugna");
        step(c.settings()["nightTheme"] == "prugna" && c.database().setting("theme") == "grafite", "sceglierne un altro cambia quello della notte");
        grafite.dress(QTime(6, 59));
        step(grafite.theme().currentId() == "prugna", "che dura fino al mattino");
        grafite.dress(QTime(7, 0));
        step(grafite.theme().currentId() == "grafite", "poi torna quello del giorno");
        c.setSetting("nightTheme", "");

        // ---------------- nuove versioni, e l'icona
        page("settings");
        click("Controlla adesso");
        step(see("È uscito Grafite 99.0.0"), "dice se c'è una versione nuova");
        QStringList menu;
        for (const auto *a : grafite.tray().menu().actions()) menu << a->text();
        step(menu.contains("Apri Grafite") && menu.contains("Notte Lunga") && menu.contains("Esci"), "il menu dell'icona ha i giochi recenti");
        shot("90-impostazioni");
    }
    { // riaprendo, con gli avvisi attivi
        { Database db(home + "/data/library.db"); db.setSetting("freeAlerts", "1"); db.setSetting("freeChecked", "0"); db.setSetting("freeSeen", "x"); db.setSetting("onlineInfo", "0"); }
        Application grafite(home + "/data", home);
        step(open(grafite) && see("Gratis su Epic Games: Orto Segreto, Treno Delle Sei"), "con l'avviso attivo, dice quali giochi gratis sono nuovi");
        step(grafite.controller().database().setting("freeSeen").contains("Orto"), "e lo dice una volta sola");
    }
    return conclude();
}
