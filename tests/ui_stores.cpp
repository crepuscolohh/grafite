// Usa i negozi dall'interfaccia vera, cliccando i pulsanti: programmi finti, nessun account, nessuna rete.
#include "fake_gog.h"
#include "ui_common.h"

#include <QClipboard>
#include <QDesktopServices>

class Browser : public QObject { // al posto del browser vero
    Q_OBJECT
public:
    QStringList opened;
public slots:
    void open(const QUrl &url) { opened << url.toString(); }
};

static QQuickItem *findTop(QQuickItem *from, const std::function<bool(QQuickItem *)> &wanted) {
    const auto children = from->childItems();
    for (auto it = children.crbegin(); it != children.crend(); ++it)
        if (auto *found = findTop(*it, wanted)) return found;
    return wanted(from) ? from : nullptr;
}

static QQuickWindow *current = nullptr;
static QString shots;
// I passi dopo dipendono da quelli prima: al primo che non riesce ci si ferma, con una schermata.
static void step(bool ok, const char *what) {
    check(ok, what);
    if (ok) return;
    if (current) current->grabWindow().save(shots + "/fallito.png");
    for (const auto &m : warnings) std::cout << m.toStdString() << std::endl;
    std::_Exit(1);
}

int main(int argc, char **argv) {
    QTemporaryDir tmp;
    isolate(tmp);
    QApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : tmp.filePath("shots");
    QDir().mkpath(out);
    shots = out;
    Browser browser;
    QDesktopServices::setUrlHandler("https", &browser, "open");
    const QString bin = tmp.filePath("bin");
    QDir().mkpath(bin);
    for (const char *name : {"legendary", "gogdl", "nile"}) {
        QFile::copy(QStringLiteral(SOURCE_DIR "/tests/fake_store.py"), bin + '/' + name);
        QFile::setPermissions(bin + '/' + name, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    FakeGog gog;
    // Copertine finte, una per gioco, servite dal server locale.
    const QStringList colours{"#264653", "#7f5539", "#386641", "#5f0f40", "#0b4f6c", "#6a040f", "#3a0ca3"};
    for (int i = 0; i < colours.size(); ++i) {
        const QColor a(colours[i]);
        picture(tmp.filePath("cover.jpg"), {400, 600}, a, a.lighter(220));
        QFile f(tmp.filePath("cover.jpg"));
        if (f.open(QIODevice::ReadOnly)) gog.images.insert("/image/" + QString::number(i), f.readAll());
    }
    {
        QDir().mkpath(tmp.path() + "/data");
        Database db(tmp.path() + "/data/library.db");
        db.setSetting("welcomed", "1");
        db.setSetting("language", "it");
        db.setSetting("useMenu", "0");
    }
    auto prepare = [&](Application &grafite) {
        auto &client = grafite.controller().stores().client();
        client.setTool(Source::Epic, bin + "/legendary");
        client.setTool(Source::Gog, bin + "/gogdl");
        client.setTool(Source::Amazon, bin + "/nile");
        client.setGogServer(gog.url());
        const bool ok = grafite.load();
        current = grafite.window();
        if (ok) current->resize(1280, 820);
        grafite.start();
        return ok;
    };
    // Trova un pulsante visibile dal suo testo: con due uguali vale quello davanti, come per chi guarda.
    auto button = [](QQuickWindow *w, const QString &text, bool first = false) {
        return (first ? findItem : findTop)(w->contentItem(), [&](QQuickItem *i) {
            return i->isVisible() && i->isEnabled() && i->metaObject()->indexOfSignal("clicked()") >= 0 &&
                   (i->property("text").toString() == text || (i->property("text").toString().isEmpty() && i->property("tip").toString() == text));
        });
    };
    auto shown = [](QQuickWindow *w, const QString &part) {
        return findItem(w->contentItem(), [&](QQuickItem *i) { return i->isVisible() && i->inherits("QQuickText") && i->property("text").toString().contains(part); }) != nullptr;
    };
    auto click = [&](QQuickWindow *w, const char *text, bool first = false) {
        QQuickItem *b = nullptr;
        const bool found = until([&] { return (b = button(w, QString::fromUtf8(text), first)); }, 4000);
        if (found) {
            wait(60); // il tempo di finire l'apertura della finestra di dialogo
            QTest::mouseClick(static_cast<QWindow *>(w), Qt::LeftButton, {}, b->mapToScene({b->width() / 2, b->height() / 2}).toPoint());
            wait(30);
        }
        if (!found) step(false, (QByteArray("c'è il pulsante ") + text).constData());
    };

    {
        Application grafite(tmp.path() + "/data", tmp.path());
        step(prepare(grafite), "la finestra si apre");
        auto *w = grafite.window();
        auto &c = grafite.controller();
        auto &s = c.stores();
        auto shot = [&](const char *name) { wait(350); w->grabWindow().save(out + '/' + name + ".png"); };
        auto count = [&](const char *section) { return c.counts()[section].toInt(); };
        auto game = [&](const char *id) { return c.database().game(id).value_or(Game{}); };
        QStringList messages;
        QObject::connect(&c, &Controller::message, &app, [&](const QString &m) { messages << m; });

        // Collegare GOG copiando l'indirizzo della pagina
        click(w, "Collega un negozio");
        shot("20-negozi");
        click(w, "GOG");
        QGuiApplication::clipboard()->setText("https://embed.gog.com/on_login_success?origin=client&code=" + QString(45, 'v')); // un codice vecchio
        wait(100);
        step(!s.client().account(Source::Gog).signedIn, "gli appunti non contano finché non si apre la pagina");
        click(w, "Apri la pagina di accesso");
        step(until([&] { return browser.opened.size() == 1; }) && browser.opened[0].startsWith("https://auth.gog.com/"), "apre la pagina di GOG nel browser");
        shot("21-accesso");
        QGuiApplication::clipboard()->setText("una frase qualunque");
        QGuiApplication::clipboard()->setText("https://embed.gog.com/on_login_success?origin=client&code=" + QString(45, 'g'));
        step(until([&] { return s.client().account(Source::Gog).signedIn; }), "riconosce da solo il codice copiato");
        step(until([&] { return count("source:4") == 5; }), "i giochi di GOG entrano in libreria");
        step(c.filter()->section() == "source:4" && w->property("page") == "library", "e la libreria li mostra");
        step(until([&] { return gog.asked.contains("/platforms/gog/external_releases/5"); }), "e chiede a GOG le loro copertine");

        // Epic, incollando un testo sbagliato e poi quello giusto
        s.client().setTool(Source::Epic, bin + "/manca");
        click(w, "Collega un negozio");
        click(w, "Epic Games");
        step(until([&] { return shown(w, "programma libero"); }), "chiede prima di scaricare il programma che serve");
        shot("19-programma");
        click(w, "Scarica legendary");
        step(until([&] { return button(w, "Apri la pagina di accesso") != nullptr; }), "poi passa all'accesso");
        s.client().setTool(Source::Epic, bin + "/legendary");
        auto paste = [&](const QString &text) {
            if (auto *f = findItem(w->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("placeholderText").toString().startsWith("Incolla"); })) f->setProperty("text", text);
            click(w, "Accedi");
        };
        paste("sbagliato");
        step(until([&] { return shown(w, "non c'è nessun codice"); }), "spiega che il testo incollato non va bene");
        paste(QString(32, 'b'));
        step(until([&] { return shown(w, "non ha accettato"); }), "spiega che il codice è stato rifiutato");
        shot("22-codice-rifiutato");
        paste(QString(32, 'a'));
        step(until([&] { return count("source:3") == 6; }), "i giochi di Epic entrano in libreria");
        click(w, "Collega un negozio");
        click(w, "Amazon Games");
        click(w, "Apri la pagina di accesso");
        step(until([&] { return browser.opened.size() == 2; }) && browser.opened[1].startsWith("https://amazon.com/"), "apre la pagina di Amazon nel browser");
        QGuiApplication::clipboard()->setText("https://www.amazon.com/?openid.oa2.authorization_code=AMZNCODE12345678&x=1");
        step(until([&] { return count("source:5") == 3; }), "i giochi di Amazon entrano in libreria");
        int painted = 0;
        for (const auto &g : c.database().games())
            c.applyArt(g.id, gog.url() + "/image/" + QString::number(painted++ % colours.size()), {});
        step(until([&] { for (const auto &g : c.database().games()) if (g.cover.isEmpty()) return false; return true; }), "scarica molte copertine senza perderne");
        for (auto g : c.database().games()) { // come se fossero arrivate dal negozio, non scelte a mano
            g.artEdited = false;
            c.database().save(g);
        }
        shot("23-libreria");

        // Installare
        c.play("epic:Ea");
        step(until([&] { return shown(w, "The EA App"); }), "dice quando un gioco ha bisogno di un altro programma");
        click(w, "Chiudi");
        c.play("epic:Good");
        step(until([&] { return shown(w, "Licenza di prova"); }), "mostra le licenze da accettare");
        step(!button(w, "Installa"), "non si installa senza accettarle");
        shot("24-installazione");
        click(w, "Licenza di prova");
        step(browser.opened.last() == "https://example.com/eula", "le licenze si possono leggere");
        step(!QFileInfo::exists(tmp.path() + "/data/stores/epic/agreed"), "finora non è stato accettato niente");
        click(w, "Le ho lette e le accetto");
        click(w, "Installa");
        step(until([&] { return game("epic:Good").availability == Availability::Installed; }), "dopo il sì installa il gioco");
        step(QFileInfo::exists(tmp.path() + "/data/stores/epic/agreed") && QFileInfo::exists(tmp.path() + "/Games/Epic Good/Bin/Game.exe"), "nella cartella mostrata");

        c.play("gog:2");
        step(until([&] { return shown(w, "liberi"); }) && shown(w, "Italiano"), "mostra spazio e lingua");
        shot("25-installazione-gog");
        click(w, "Installa");
        c.play("gog:5"); // Linux, resta in coda
        step(until([&] { return button(w, "Installa") != nullptr; }), "propone la versione per Linux");
        step(shown(w, "Versione") && shown(w, "Linux"), "e lascia scegliere quella per Windows");
        click(w, "Installa");
        w->setProperty("page", "downloads");
        step(until([&] { return s.tasks()["gog:2"].toMap()["percent"].toDouble() > 30; }), "il download avanza");
        shot("26-download");
        click(w, "Pausa", true); // nell'elenco dei download, la prima riga
        step(until([&] { return s.tasks()["gog:2"].toMap()["state"].toInt() == 3; }), "si mette in pausa");
        step(until([&] { return game("gog:5").availability == Availability::Installed; }), "intanto parte il successivo");
        c.play("gog:2");
        step(messages.last().contains("Gog Slow"), "un gioco a metà non si avvia");
        QMetaObject::invokeMethod(w, "openGame", Q_ARG(QVariant, "gog:2"));
        shot("27-gioco-in-pausa");
        click(w, "Riprendi");
        step(until([&] { return !s.currentId().isEmpty(); }), "riprende");

        // Chiudere durante un download
        w->close();
        step(until([&] { return button(w, "Lasciala aperta") != nullptr; }, 2000) && w->isVisible(), "prima di chiudere avvisa del download");
        shot("28-chiusura");
        click(w, "Lasciala aperta");
        step(until([&] { return game("gog:2").availability == Availability::Installed; }), "il download arriva in fondo");

        // Avviare: il gioco Linux finto scrive e finisce da solo
        c.setPollInterval(100);
        c.play("gog:5");
        step(until([&] { return c.active().size() == 1; }), "avvia un gioco di GOG");
        c.uninstall("gog:5", false);
        step(s.tasks().isEmpty(), "un gioco aperto non si disinstalla");
        gog.update = true;
        write(bin + "/new-version", "x");
        s.sync(4);
        step(until([&] { return s.updates().size() == 2; }), "trova gli aggiornamenti");
        s.update("gog:5");
        wait(200);
        step(c.active().isEmpty() || s.tasks()["gog:5"].toMap()["state"].toInt() == 0, "l'aggiornamento aspetta la fine della partita");
        step(until([&] { return game("gog:5").version == "1.6"; }), "poi parte da solo");

        // Problemi e registro
        c.play("epic:Full");
        step(until([&] { return shown(w, "liberi"); }), "le licenze già accettate non si chiedono di nuovo");
        click(w, "Installa");
        step(until([&] { return shown(w, "Non c'è abbastanza spazio sul disco."); }), "spiega il motivo di un problema");
        shot("29-problema");
        click(w, "Mostra il registro");
        step(until([&] { return findItem(w->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("readOnly").toBool() && i->property("text").toString().contains("Failure"); }) != nullptr; }), "e ne mostra il registro");
        click(w, "Chiudi");
        w->setProperty("page", "downloads");
        shot("30-download-e-aggiornamenti");
        click(w, "Annulla");
        click(w, "Annulla ed elimina");
        step(until([&] { return s.downloads().isEmpty(); }), "si può rinunciare");
        step(!QFileInfo::exists(tmp.path() + "/Games/Epic Full"), "senza lasciare niente sul disco");

        // Disinstallare
        c.setCurrentId("gog:2");
        const QString folder = game("gog:2").installDir;
        QMetaObject::invokeMethod(w, "openGame", Q_ARG(QVariant, "gog:2"));
        click(w, "Altre azioni");
        shot("31-menu");
        click(w, "Disinstalla…");
        step(until([&] { return shown(w, folder); }), "prima di cancellare mostra la cartella");
        shot("32-disinstallazione");
        click(w, "Disinstalla");
        step(until([&] { return game("gog:2").availability == Availability::NotInstalled; }) && !QFileInfo::exists(folder), "poi la cancella");

        w->setProperty("page", "settings");
        if (auto *f = findItem(w->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("contentHeight").toDouble() > 1500; })) f->setProperty("contentY", 760);
        shot("33-impostazioni-negozi");
        // Uscire da un negozio
        s.signOut(5);
        step(until([&] { return !s.client().account(Source::Amazon).signedIn && count("source:5") == 0; }), "uscendo da Amazon i suoi giochi mai toccati spariscono");
        s.signOut(4);
        step(until([&] { return count("source:4") == 1; }), "uscendo da GOG resta il gioco installato");

        // Chiusura durante un download: riprende alla riapertura
        c.play("epic:Slow");
        until([&] { return shown(w, "liberi"); });
        click(w, "Installa");
        step(until([&] { return s.tasks()["epic:Slow"].toMap()["percent"].toDouble() > 30; }), "un ultimo download");
    }
    {
        Application again(tmp.path() + "/data", tmp.path());
        step(prepare(again), "si riapre");
        step(again.controller().stores().tasks()["epic:Slow"].toMap()["percent"].toDouble() > 30, "il download interrotto riprende da dov'era");
        step(until([&] { const auto g = again.controller().database().game("epic:Slow"); return g && g->availability == Availability::Installed; }), "e finisce");
    }
    current = nullptr;
    return conclude();
}

#include "ui_stores.moc"
