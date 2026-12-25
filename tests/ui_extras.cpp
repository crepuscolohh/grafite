// Consigli, pause, comandi rapidi, giochi appena scaricati, diagnosi e trasloco, dall'interfaccia vera.
#include "ui_common.h"

#include <QProcess>

static QQuickWindow *current = nullptr;
static QString shots;
static void step(bool ok, const char *what) {
    check(ok, what);
    if (ok) return;
    if (current) current->grabWindow().save(shots + "/fallito.png");
    for (const auto &m : warnings) std::cout << m.toStdString() << std::endl;
    std::_Exit(1);
}
static QQuickItem *findTop(QQuickItem *from, const std::function<bool(QQuickItem *)> &wanted) {
    const auto children = from->childItems();
    for (auto it = children.crbegin(); it != children.crend(); ++it)
        if (auto *found = findTop(*it, wanted)) return found;
    return wanted(from) ? from : nullptr;
}

struct FakeNotifier : Notifier { // annota invece di disturbare chi prova
    QStringList &log;
    explicit FakeNotifier(QStringList &l) : log(l) {}
    quint32 notify(const QString &title, const QString &text, quint32) override { log << title + ": " + text; return 7; }
    void closeNotification(quint32 id) override { log << "chiudi " + QString::number(id); }
};

int main(int argc, char **argv) {
    QTemporaryDir tmp;
    isolate(tmp);
    QApplication app(argc, argv);
    shots = argc > 1 ? QString::fromLocal8Bit(argv[1]) : tmp.filePath("shots");
    QDir().mkpath(shots);
    QStringList desktop;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    write(tmp.path() + "/g/gioco.sh", "#!/bin/sh\necho \"argomenti: $*\"\nexec sleep 60\n", true);
    write(tmp.path() + "/g/rotto.sh", "#!/bin/sh\necho './rotto: error while loading shared libraries: libSDL2-2.0.so.0: cannot open shared object file: No such file or directory' >&2\nexit 127\n", true);
    {
        QDir().mkpath(tmp.path() + "/data");
        Database db(tmp.path() + "/data/library.db");
        for (const auto &[key, value] : {std::pair{"welcomed", "1"}, {"language", "it"}, {"useMenu", "0"}, {"useSteam", "0"}})
            db.setSetting(key, value);
        const char *names[] = {"Notte Lunga", "Cinder Vale", "Cobalt Run", "Deep Harbor", "Lantern Road", "Mistral", "Glass Meridian", "Rotto"};
        int n = 0;
        for (const char *name : names) {
            const QString key = QString(name).remove(' ').toLower();
            const QColor a = QColor::fromHsv((200 + n * 47) % 360, 170, 90), b = QColor::fromHsv((230 + n * 47) % 360, 150, 210);
            Game g;
            g.id = "manual:" + key;
            g.title = name;
            g.program = tmp.path() + (g.title == "Rotto" ? "/g/rotto.sh" : "/g/gioco.sh");
            g.cover = tmp.path() + "/data/art/" + key + ".jpg"; // dove le mette Grafite
            g.hero = tmp.path() + "/data/art/" + key + "-hero.jpg";
            picture(g.cover, {600, 900}, a, b);
            picture(g.hero, {1920, 620}, a, b);
            g.addedAt = now - 400 * 86400;
            db.save(g);
            // Un anno di partite: più nei fine settimana, più la sera, i primi giochi più degli ultimi.
            for (int day = 2; n < 6 && day < 360; day += 3 + n * 4) {
                const QDate d = QDate::currentDate().addDays(-day);
                const int hour = 17 + (day * 7 + n) % 6, minutes = (d.dayOfWeek() > 5 ? 110 : 40) + (day * 13) % 50;
                const qint64 at = QDateTime(d, QTime(hour, (day * 11) % 60)).toSecsSinceEpoch();
                db.addSession({0, g.id, {}, at, at + minutes * 60, false});
                g.lastPlayed = qMax(g.lastPlayed, at + minutes * 60);
                g.playSeconds += minutes * 60;
            }
            db.save(g);
            ++n;
        }
    }
    QDir().mkpath(tmp.path() + "/Downloads");

    auto open = [&](Application &grafite) {
        auto &c = grafite.controller();
        c.setPollInterval(100);
        grafite.extras().setNotifier(std::make_unique<FakeNotifier>(desktop));
        grafite.extras().arrivals().setPatience(60);
        const bool ok = grafite.load();
        current = grafite.window();
        if (ok) { current->resize(1280, 820); current->requestActivate(); }
        grafite.start();
        return ok;
    };
    auto button = [](const QString &text) {
        return findTop(current->contentItem(), [&](QQuickItem *i) {
            return i->isVisible() && i->isEnabled() && i->metaObject()->indexOfSignal("clicked()") >= 0 &&
                   (i->property("text").toString() == text || i->property("modelData").toString() == text || (i->property("text").toString().isEmpty() && i->property("tip").toString() == text));
        });
    };
    auto shown = [](const QString &part) {
        return findItem(current->contentItem(), [&](QQuickItem *i) { return i->isVisible() && i->inherits("QQuickText") && i->property("text").toString().contains(part); }) != nullptr;
    };
    auto see = [&](const char *part) { return until([&] { return shown(QString::fromUtf8(part)); }, 4000); };
    auto click = [&](const char *text) {
        QQuickItem *b = nullptr;
        if (!until([&] { return (b = button(QString::fromUtf8(text))); }, 4000)) step(false, (QByteArray("c'è il pulsante ") + text).constData());
        wait(60);
        const qreal below = b->mapToScene({0, b->height()}).y() - current->height() + 12;
        for (auto *up = b->parentItem(); up && below > 0; up = up->parentItem())
            if (up->property("contentY").isValid()) { up->setProperty("contentY", up->property("contentY").toReal() + below); wait(60); break; }
        QTest::mouseClick(static_cast<QWindow *>(current), Qt::LeftButton, {}, b->mapToScene({b->width() / 2, b->height() / 2}).toPoint());
        wait(30);
    };
    auto shot = [&](const char *name) { wait(350); current->grabWindow().save(shots + '/' + name + ".png"); };
    auto call = [&](const char *f, const QVariant &a = {}) { a.isValid() ? QMetaObject::invokeMethod(current, f, Q_ARG(QVariant, a)) : QMetaObject::invokeMethod(current, f); };
    auto field = [&](const char *hint) {
        return findTop(current->contentItem(), [&](QQuickItem *i) { return i->isVisible() && i->property("placeholderText").toString().startsWith(QString::fromUtf8(hint)); });
    };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = {}) { QTest::keyClick(static_cast<QWindow *>(current), k, m); wait(40); };
    auto type = [&](const char *hint, const QString &text) {
        auto *f = field(hint);
        if (!f) step(false, (QByteArray("c'è il campo ") + hint).constData());
        f->forceActiveFocus();
        f->setProperty("text", QString());
        for (const QChar ch : text) QTest::keyClick(static_cast<QWindow *>(current), ch.toLatin1());
        wait(40);
    };
    const QString broken = "manual:rotto";
    const QString archive = tmp.filePath("libreria.grafite");

    {
        Application grafite(tmp.path() + "/data", tmp.path());
        step(open(grafite), "la finestra si apre");
        auto &c = grafite.controller();
        auto &extras = grafite.extras();
        auto stop = [&](const QString &id) { c.stop(id); step(until([&] { return c.active().isEmpty(); }), "il gioco finisce"); };

        click("Cosa gioco?");
        step(see("Quanto tempo hai?"), "«Cosa gioco?» chiede quanto tempo c'è");
        click("Un'ora");
        shot("50-cosa-gioco");
        const auto first = extras.suggest(60, 0), second = extras.suggest(60, 1);
        step(!first["id"].toString().isEmpty() && !first["why"].toString().isEmpty() && first["id"] != second["id"], "propone un gioco, dice perché, e ne ha un altro");
        click("Un altro");
        step(shown(second["title"].toString()), "«Un altro» lo mostra");
        click("Gioca");
        step(until([&] { return c.active().size() == 1; }) && c.active()[0].toMap()["id"] == second["id"], "e lo avvia");
        c.setSetting("breakEvery", 60);
        extras.lookAtTheClock(now + 3500);
        step(!desktop.join('\n').contains("È ora di una pausa"), "prima di un'ora nessun promemoria");
        extras.lookAtTheClock(now + 3700);
        extras.lookAtTheClock(now + 3720);
        step(desktop.filter("È ora di una pausa").size() == 1, "dopo un'ora di gioco ricorda la pausa, una volta");
        stop(second["id"].toString());
        step(desktop.contains("chiudi 7"), "e il promemoria sparisce con il gioco");

        key(Qt::Key_K, Qt::ControlModifier);
        step(until([&] { return field("Un gioco, o qualcosa") != nullptr; }), "Ctrl+K apre i comandi rapidi");
        type("Un gioco, o qualcosa", "ha");
        shot("51-comandi");
        type("Un gioco, o qualcosa", "lant");
        key(Qt::Key_Return, Qt::ControlModifier);
        step(until([&] { return current->property("page") == "game" && c.currentId() == "manual:lanternroad"; }), "quattro lettere e Ctrl+Invio aprono la pagina di un gioco");
        key(Qt::Key_K, Qt::ControlModifier);
        type("Un gioco, o qualcosa", "impo");
        key(Qt::Key_Return);
        step(until([&] { return current->property("page") == "settings"; }), "e anche le impostazioni");

        write(tmp.path() + "/Downloads/appunti.txt", "ciao");
        write(tmp.path() + "/Downloads/Super Volpe-x86_64.AppImage", QByteArray("\x7f" "ELF") + QByteArray(4000, 'x'));
        step(see("è appena stato scaricato"), "si accorge di un gioco appena scaricato");
        shot("52-appena-scaricato");
        click("Aggiungi alla libreria…");
        step(see("Super Volpe"), "e lo propone nella solita finestra");
        click("Annulla");

        c.play(broken);
        step(see("Scopri perché"), "se un gioco non parte lo dice, e offre di cercare il motivo");
        click("Scopri perché");
        step(see("Manca la libreria libSDL2-2.0.so.0"), "trova la libreria che manca");
        step(shown("sudo apt install") && button("Copia il comando"), "e dà il comando da copiare, senza eseguirlo");
        shot("53-perche-non-parte");
        click("Chiudi");

        if (!grafite.pro().status().included()) { // una copia senza Pro lo dice, e non mostra pulsanti che non portano a niente
            for (const char *name : {"Statistiche", "Album", "Modalità controller"}) step(!button(QString::fromUtf8(name)), "nella barra non c'è ciò che manca");
            call("openGame", "manual:mistral");
            step(see("Panoramica") && !shown("Salvataggi") && !shown("Diario"), "né nella pagina di un gioco");
            shot("54-gioco-senza-pro");
            current->setProperty("page", "pro");
            step(see("compilata dal codice pubblico") && shown("Copie dei salvataggi") && !field("GRAF-"), "la pagina di Pro spiega cos'è e perché qui non c'è");
            shot("55-pro-non-compreso");
            current->setProperty("page", "settings");
            step(see("Apri il file di una libreria…") && !shown("Salva la mia libreria"), "un file di libreria si può aprire");
            shot("56-impostazioni-senza-pro");
            click("Nuova collezione");
            step(see("Crea"), "una nuova collezione si crea subito");
            click("Annulla");
        }
    }
    {
        // La libreria di un altro computer, scritta da Grafite Pro.
        write(tmp.path() + "/x/library.json", R"({"grafite":1,"madeAt":1700000000,"games":[
            {"id":"manual:mistral","source":2,"kind":0,"title":"Mistral","playSeconds":900000},{"id":"manual:faro","source":2,"kind":0,"title":"Il Faro","playSeconds":60}],
            "diary":[["manual:faro",1700000000,"La terza chiave"]],
            "collections":[{"name":"Brevi","rules":{"any":false,"rules":[{"field":"played","op":"less","value":2}]},"games":[]},{"name":"Sera","games":["manual:faro"]}]})");
        QProcess::execute("tar", {"-czf", archive, "-C", tmp.path() + "/x", "library.json"});
        Application grafite(tmp.path() + "/data", tmp.path());
        step(open(grafite), "si riapre");
        auto &c = grafite.controller();
        auto &extras = grafite.extras();
        extras.openFrom(tmp.path() + "/g/gioco.sh");
        step(see("Questo file non si può aprire"), "un file qualunque viene rifiutato con una spiegazione");
        click("Chiudi");
        extras.openFrom(archive);
        step(see("Aggiungere questa libreria alla tua?") && see("2 giochi"), "il file dice cosa contiene, prima di toccare qualcosa");
        shot("57-trasloco");
        step(c.library().games().size() == 8, "niente è ancora cambiato");
        click("Aggiungila");
        step(until([&] { return !extras.transferring() && c.library().games().size() == 9; }), "si aggiunge solo ciò che manca");
        step(c.library().find("manual:mistral")->playSeconds == 900000 && c.database().diary("manual:faro").size() == 1, "con le ore e il diario");
        const bool pro = grafite.pro().status().included();
        step(c.database().collections().size() == 2 && c.collections().size() == (pro ? 2 : 1), "le collezioni intelligenti si conservano, e si vedono solo con Pro");
    }
    return conclude();
}
