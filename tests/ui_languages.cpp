// Apre ogni parte dell'interfaccia in una lingua (primo argomento) e controlla che i testi ci stiano:
// né tagliati, né uno sopra l'altro, né fuori dal loro pulsante o dalla finestra.
#include "languages.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRegularExpression>

static QQuickWindow *current = nullptr;
static QStringList problems;

static bool within(QQuickItem *item, const char *type) {
    for (auto *up = item->parentItem(); up; up = up->parentItem())
        if (up->inherits(type)) return true;
    return false;
}
static QQuickItem *ancestor(QQuickItem *item, const char *type) {
    auto *up = item->parentItem();
    while (up && !up->inherits(type)) up = up->parentItem();
    return up;
}
// Il rettangolo occupato davvero dalle lettere, non quello del riquadro che le contiene.
static QRectF ink(QQuickItem *text) {
    const qreal w = qMin(text->property("contentWidth").toReal(), text->width()), h = text->property("contentHeight").toReal();
    const int across = text->property("effectiveHorizontalAlignment").toInt(), down = text->property("verticalAlignment").toInt();
    const qreal left = text->property("leftPadding").toReal(), right = text->property("rightPadding").toReal();
    const qreal top = text->property("topPadding").toReal(), bottom = text->property("bottomPadding").toReal();
    const qreal x = across == Qt::AlignRight ? text->width() - right - w : across == Qt::AlignHCenter ? left + (text->width() - left - right - w) / 2 : left;
    const qreal y = down == Qt::AlignBottom ? text->height() - bottom - h : down == Qt::AlignVCenter ? top + (text->height() - top - bottom - h) / 2 : top;
    return text->mapRectToScene({x, y, w, h});
}
static bool isPicture(QQuickItem *i) { return i->width() == 1080 && i->height() == 1350; } // l'immagine dell'anno, disegnata fuori dallo schermo
static void collect(QQuickItem *from, QList<QQuickItem *> &texts, QList<QQuickItem *> &controls) {
    if (!from->isVisible() || from->opacity() == 0) return;
    if (from->inherits("QQuickText") && !from->property("text").toString().isEmpty()) texts << from;
    if (from->inherits("QQuickAbstractButton") || from->inherits("QQuickComboBox") || from->inherits("QQuickSlider") || from->inherits("QQuickTextField")) controls << from;
    for (auto *child : from->childItems()) collect(child, texts, controls);
}
static void inspect(const QString &where) {
    QList<QQuickItem *> texts, controls, drawn;
    if (auto *card = findItem(current->contentItem(), [](QQuickItem *i) { return i->isVisible() && isPicture(i); })) {
        collect(card, drawn, controls);
        for (auto *t : std::as_const(drawn)) {
            const QRectF r = ink(t), box = card->mapRectToScene({0, 0, card->width(), card->height()});
            const QString text = "«" + t->property("text").toString().simplified() + "»";
            if (t->property("truncated").toBool() || !box.adjusted(-1, -1, 1, 1).contains(r)) problems << where + ": non sta nell'immagine dell'anno " + text;
            for (auto *other : std::as_const(drawn))
                if (other != t && r.adjusted(2, 2, -2, -2).intersects(ink(other).adjusted(2, 2, -2, -2))) problems << where + ": sovrapposti nell'immagine dell'anno " + text;
        }
    }
    auto *overlay = findItem(current->contentItem(), [](QQuickItem *i) { return i->inherits("QQuickOverlay"); });
    const bool dialog = overlay && overlay->isVisible() && !overlay->childItems().isEmpty();
    auto *pad = current->property("pad").toBool() ? padView(current) : nullptr; // copre tutto il resto
    collect(dialog ? overlay : pad ? pad : current->contentItem(), texts, controls);
    texts.removeIf([&](QQuickItem *t) { return drawn.contains(t); });
    auto complain = [&](const QString &what) { problems << where + ": " + what; };
    auto quote = [](QQuickItem *t) { return "«" + t->property("text").toString().simplified().left(70) + "»"; };
    for (auto *t : texts) {
        const QRectF r = ink(t);
        if (t->property("truncated").toBool() && t->property("elide").toInt() != 2) // 2 = nel mezzo: percorsi
            complain("tagliato " + quote(t) + QString(" (%1 px)").arg(t->width()));
        if (auto *b = ancestor(t, "QQuickAbstractButton"); b && !t->parentItem()->property("elide").isValid()) {
            const QRectF box = b->mapRectToScene({0, 0, b->width(), b->height()});
            if (r.left() < box.left() - 1 || r.right() > box.right() + 1) complain("esce dal pulsante " + quote(t));
        }
        if (auto *p = ancestor(t, "QQuickPopupItem")) {
            const QRectF box = p->mapRectToScene({0, 0, p->width(), p->height()});
            if (r.left() < box.left() - 1 || r.right() > box.right() + 1) complain("esce dalla finestra di dialogo " + quote(t));
            if (box.bottom() > current->height() + 1 || box.top() < -1) complain("finestra di dialogo più alta dello schermo, " + quote(t));
        }
        auto *list = ancestor(t, "QQuickListView");
        if (!(list && list->property("orientation").toInt() == Qt::Horizontal) && (r.left() < -1 || r.right() > current->width() + 1))
            complain("esce dalla finestra " + quote(t));
    }
    for (auto *b : controls) {
        const QRectF box = b->mapRectToScene({0, 0, b->width(), b->height()});
        if (!within(b, "QQuickListView") && (box.left() < -1 || box.right() > current->width() + 1))
            complain("pulsante fuori dalla finestra «" + b->property("text").toString() + b->property("tip").toString() + "»");
        if (auto *p = ancestor(b, "QQuickPopupItem"); p && p->inherits("QQuickPopupItem")) {
            const QRectF around = p->mapRectToScene({0, 0, p->width(), p->height()});
            if (box.left() < around.left() - 1 || box.right() > around.right() + 1) complain("pulsante fuori dalla finestra di dialogo «" + b->property("text").toString() + "»");
        }
    }
    // Due cose sovrapposte: solo fra chi scorre insieme.
    const qreal slack = 2;
    for (int i = 0; i < texts.size(); ++i) {
        auto *a = texts[i];
        const QRectF ra = ink(a).adjusted(slack, slack, -slack, -slack);
        auto together = [&](QQuickItem *b) { return ancestor(b, "QQuickFlickable") == ancestor(a, "QQuickFlickable") && ancestor(b, "QQuickPopupItem") == ancestor(a, "QQuickPopupItem"); };
        for (int j = i + 1; j < texts.size(); ++j)
            if (together(texts[j]) && ra.intersects(ink(texts[j]).adjusted(slack, slack, -slack, -slack)))
                complain("sovrapposti " + quote(a) + " e " + quote(texts[j]));
        for (auto *b : controls)
            if (!b->isAncestorOf(a) && together(b) && ra.intersects(b->mapRectToScene({0, 0, b->width(), b->height()})))
                complain(quote(a) + " finisce sotto il pulsante «" + b->property("text").toString() + b->property("tip").toString() + "»");
    }
}

// Dopo il passaggio all'inglese, i testi rimasti nella lingua di prima.
static QStringList leftovers(const QString &code, const QColor &danger) {
    static QList<QRegularExpression> before, english;
    auto pattern = [](QString text) {
        text = QRegularExpression::escape(text).replace(QRegularExpression("%(?:\\\\)?[n\\d]"), "\x01").replace("\\\x01", "\x01").replace('\x01', ".+");
        return QRegularExpression("^" + text + "$", QRegularExpression::DotMatchesEverythingOption);
    };
    if (before.isEmpty()) {
        QVariantMap all;
        for (const char *folder : {":/i18n/", ":/pro/i18n/"}) // il secondo c'è solo con Pro
            if (QFile f(folder + code + ".json"); f.open(QIODevice::ReadOnly)) all.insert(QJsonDocument::fromJson(f.readAll()).object().toVariantMap());
        if (all.isEmpty()) return {"manca " + code};
        for (auto it = all.begin(); it != all.end(); ++it) {
            const auto forms = it.value().typeId() == QMetaType::QVariantMap ? it.value().toMap().values() : QVariantList{it.value().toString()};
            for (const auto &form : forms)
                if (form.toString() != it.key() && form.toString().size() > 3 && !form.toString().startsWith("%1")) before << pattern(form.toString());
            english << pattern(it.key().startsWith('%') ? QString(it.key()).replace("(s)", "s") : it.key());
        }
    }
    QStringList found;
    QList<QQuickItem *> texts, controls;
    collect(current->contentItem(), texts, controls);
    for (auto *t : std::as_const(texts)) {
        if (t->property("color").value<QColor>() == danger) continue; // il motivo di un download non riuscito è stato scritto quando è successo
        for (const QString &piece : t->property("text").toString().split(", ")) {
            auto matches = [&](const QRegularExpression &e) { return e.match(piece).hasMatch(); };
            if (std::any_of(before.begin(), before.end(), matches) && std::none_of(english.begin(), english.end(), matches)) found << piece;
        }
    }
    return found;
}

int main(int argc, char **argv) {
    const QString code = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("en");
    QTemporaryDir tmp;
    isolate(tmp);
    qputenv("LANG", "it_IT.UTF-8");
    QApplication app(argc, argv);
    const QString shots = (argc > 2 ? QString::fromLocal8Bit(argv[2]) : tmp.filePath("shots")) + "/lingue";
    QDir().mkpath(shots);
    const QString bin = tmp.filePath("bin");
    QDir().mkpath(bin);
    QFile::copy(QStringLiteral(SOURCE_DIR "/tests/fake_store.py"), bin + "/legendary");
    QFile::setPermissions(bin + "/legendary", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    int width = 0;
    auto look = [&](const QString &where) {
        wait(90);
        inspect(QString("%1 a %2").arg(where).arg(width));
        current->grabWindow().save(QString("%1/%2-%3-%4.png").arg(shots, code, QString::number(width), where));
    };
    auto size = [&](int w, int h) { width = w; current->resize(w, h); wait(60); };

    { // Primo avvio, su un computer in italiano: si parte in inglese.
        Application grafite(tmp.path() + "/new", tmp.path());
        check(grafite.load(), "la finestra si apre");
        current = grafite.window();
        auto &c = grafite.controller();
        check(c.firstRun() && c.settings()["language"] == "en", "al primo avvio la lingua è l'inglese, qualunque sia quella del sistema");
        QStringList codes;
        for (const auto &l : c.languages()) codes << l.toMap()["code"].toString();
        for (const char *known : {"en", "it", "es", "fr", "de", "pt"}) check(codes.contains(QLatin1String(known)), known);
        if (code != u"en") c.setSetting("language", code);
        c.setMenuDirs({tmp.path() + "/system/applications"}); // non il menu di chi prova
        for (const char *name : {"Mahjong", "Solitaire"})
            write(tmp.path() + "/system/applications/" + QByteArray(name) + ".desktop", QByteArray("[Desktop Entry]\nType=Application\nCategories=Game;\nExec=true\nName=") + name + "\n");
        size(900, 600);
        auto *welcome = findItem(current->contentItem(), [](QQuickItem *i) { return i->property("onlineArt").isValid() && i->property("step").isValid(); });
        look("benvenuto-1");
        grafite.start();
        if (welcome) {
            until([&] { return !welcome->property("found").isNull(); });
            welcome->setProperty("step", 1);
        }
        look("benvenuto-2");
        c.finishWelcome(false, {}, false);
        check(c.database().setting("language") == code, "la lingua del primo avvio resta quella");
    }
    { // Una libreria nata prima, senza una lingua scelta: resta quella del sistema.
        QDir().mkpath(tmp.path() + "/old");
        { Database db(tmp.path() + "/old/library.db"); db.setSetting("welcomed", "1"); db.setSetting("useMenu", "0"); }
        Application grafite(tmp.path() + "/old", tmp.path());
        check(grafite.load() && grafite.controller().settings()["language"] == "it", "chi usava già Grafite in italiano lo ritrova in italiano");
        grafite.controller().setSetting("language", "xx");
        check(grafite.controller().settings()["language"] == "en", "una lingua che non c'è diventa inglese");
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    write(tmp.path() + "/g/gioco.sh", "#!/bin/sh\necho './rotto: error while loading shared libraries: libSDL2-2.0.so.0: cannot open shared object file: No such file or directory' >&2\nexit 127\n", true);
    write(tmp.path() + "/g/gioco.exe", QByteArray("MZ") + QByteArray(100, '\0'));
    {
        QDir().mkpath(tmp.path() + "/data");
        Database db(tmp.path() + "/data/library.db");
        for (const auto &[key, value] : {std::pair{"welcomed", "1"}, {"useMenu", "0"}, {"useSteam", "0"}}) db.setSetting(key, value);
        db.setSetting("language", code);
        const char *names[] = {"Aurora", "Cinder", "Cobalt", "Mistral"};
        for (int n = 0; n < 4; ++n) {
            Game g;
            g.id = "manual:" + QString::number(n);
            g.title = QLatin1String(names[n]);
            g.kind = n == 1 ? Kind::Windows : Kind::Native;
            g.program = tmp.path() + (n == 1 ? "/g/gioco.exe" : "/g/gioco.sh");
            g.installDir = tmp.path() + "/g";
            g.sizeBytes = 4200000000 + n;
            g.cover = tmp.path() + "/data/art/" + QString::number(n) + ".jpg";
            const QColor a = QColor::fromHsv((200 + n * 47) % 360, 170, 90);
            picture(g.cover, {300, 450}, a, a.lighter(200));
            g.addedAt = now - 400 * 86400;
            db.save(g);
            for (int day = 1; n < 3 && day < 300; day += 2 + n * 3) {
                const qint64 at = now - day * 86400;
                db.addSession({0, g.id, {}, at, at + 5400 + day * 40, false});
                g.lastPlayed = qMax(g.lastPlayed, at + 5400);
                g.playSeconds += 5400 + day * 40;
            }
            db.save(g);
        }
    }
    {
        Application grafite(tmp.path() + "/data", tmp.path());
        auto &c = grafite.controller();
        proBefore(grafite);
        QStringList pages{"library", "free", "storage", "pro", "downloads", "settings"};
        c.stores().client().setTool(Source::Epic, bin + "/legendary");
        check(grafite.load(), "la libreria si apre");
        current = grafite.window();
        grafite.start();
        size(900, 600);
        auto tabItem = [&] { return findItem(current->contentItem(), [](QQuickItem *i) { return i->isVisible() && i->property("names").toList().size() >= 3 && i->property("index").isValid(); }); };
        auto tabs = [&] { auto *t = tabItem(); return t ? int(t->property("names").toList().size()) : 0; };
        auto page = [&](const QString &name) { current->setProperty("page", name); };
        auto call = [&](QObject *on, const char *f, const QVariant &a) { QMetaObject::invokeMethod(on, f, Q_ARG(QVariant, a)); };
        const QStringList others = proPages();
        for (const auto &name : pages + others) { page(name); look("senza-pro-" + name); }
        proOn(grafite);
        pages += others;
        auto &s = c.stores();
        s.signIn(3, QString(32, 'a'));
        check(until([&] { return c.counts()["source:3"].toInt() == 6; }), "si collega un negozio");
        proFill(grafite, "manual:0");
        c.createCollection("Co-op", "manual:0");
        write(tmp.path() + "/saves/slot.sav", "uno");
        s.install("epic:Full", {{"folder", tmp.path() + "/Games"}, {"agreed", true}});
        until([&] { return s.tasks()["epic:Full"].toMap()["state"].toInt() == 4; }, 5000);
        for (QObject *o : current->findChildren<QObject *>()) // l'avviso dello spazio che manca coprirebbe tutto
            if (o->inherits("QQuickPopup") && o->property("visible").toBool()) QMetaObject::invokeMethod(o, "close");
        until([&] { auto *o = findItem(current->contentItem(), [](QQuickItem *i) { return i->inherits("QQuickPopupItem") && i->isVisible(); }); return !o; }, 1500);
        c.setSetting("scheduleOn", true);
        c.setSetting("scheduleFrom", QTime((QTime::currentTime().hour() + 2) % 24, 0).toString("HH:mm"));
        c.setSetting("scheduleTo", QTime((QTime::currentTime().hour() + 3) % 24, 0).toString("HH:mm"));
        s.install("epic:Good", {{"folder", tmp.path() + "/Games"}, {"agreed", true}});

        for (const auto &[w, h] : {std::pair{900, 600}, {1280, 820}}) {
            size(w, h);
            for (const auto &name : pages) { page(name); look(name); }
            c.setSetting("view", "list");
            page("library");
            look("elenco");
            c.setSetting("view", "grid");
            for (const char *id : {"manual:0", "manual:1", "epic:Good"}) {
                call(current, "openGame", QLatin1String(id));
                for (int tab = 0; tab < tabs(); ++tab) {
                    tabItem()->setProperty("index", tab);
                    look(QString("gioco-%1-%2").arg(QString(id).replace(':', '-')).arg(tab));
                }
            }
            page("library");
            // Ogni finestra di dialogo e ogni menu, senza doverli nominare: anche quelli che verranno.
            int opened = 0;
            QList<QPointer<QObject>> popups; // aprendone una, l'interfaccia può distruggere e rifare le altre
            for (QObject *o : current->findChildren<QObject *>())
                if (o->inherits("QQuickPopup")) popups << o;
            for (const auto &o : std::as_const(popups))
                if (o && o->property("visible").toBool()) QMetaObject::invokeMethod(o, "close"); // per esempio l'avviso del download non riuscito
            wait(250);
            for (const auto &o : std::as_const(popups)) {
                if (!o) continue;
                if (!o->inherits("QQuickPopup") || o->inherits("QQuickToolTip") || !o->property("visible").isValid()) continue;
                bool inner = false;
                for (auto *up = o->parent(); up && !inner; up = up->parent()) inner = up->inherits("QQuickMenu");
                if (inner) continue; // un sottomenu, si apre dal suo
                const bool sheet = o->property("bodyHeight").isValid(), menu = o->inherits("QQuickMenu");
                if (!sheet && !menu && o->metaObject()->indexOfMethod("start()") < 0) continue;
                const auto *m = o->metaObject();
                const QVariant id = "manual:0";
                if (m->indexOfMethod("start()") >= 0) QMetaObject::invokeMethod(o, "start");
                else if (m->indexOfMethod("start(QVariant)") >= 0) call(o, "start", o->property("plan").isValid() ? QVariant("epic:Good") : QVariant(3));
                else if (m->indexOfMethod("show(QVariant)") >= 0) call(o, "show", id);
                else if (m->indexOfMethod("ask(QVariant)") >= 0) call(o, "ask", QVariant::fromValue(nullptr));
                else if (m->indexOfMethod("ask(QVariant,QVariant)") >= 0) QMetaObject::invokeMethod(o, "ask", Q_ARG(QVariant, m->indexOfProperty("collection") >= 0 ? QVariant::fromValue(nullptr) : id), Q_ARG(QVariant, QVariant("Aurora")));
                else if (sheet) {
                    if (o->property("game").isValid()) o->setProperty("game", c.current());
                    if (o->property("job").isValid()) o->setProperty("job", QVariantMap{{"title", "Aurora"}, {"action", 0}, {"id", "x"}});
                    if (o->property("store").isValid()) o->setProperty("store", QVariantMap{{"name", "Epic Games"}, {"source", 3}});
                    QMetaObject::invokeMethod(o, "open");
                } else QMetaObject::invokeMethod(o, "open");
                wait(170);
                if (!o || !o->property("visible").toBool()) continue;
                ++opened;
                look(QString("%1-%2").arg(menu ? "menu" : "finestra").arg(opened, 2, 10, QChar('0')));
                if (o) QMetaObject::invokeMethod(o, "close");
                until([&] { return !o || !o->property("visible").toBool(); }, 1000);
            }
            check(opened >= (others.isEmpty() ? 15 : 20), "si aprono finestre di dialogo e menu");
            // Le liste a tendina delle impostazioni.
            page("settings");
            wait(60);
            QList<QQuickItem *> texts, controls;
            collect(current->contentItem(), texts, controls);
            QList<QPointer<QObject>> lists;
            for (auto *box : std::as_const(controls)) lists << box->property("popup").value<QObject *>();
            for (const auto &popup : std::as_const(lists))
                if (popup) {
                    QMetaObject::invokeMethod(popup, "open");
                    wait(60);
                    inspect("tendina a " + QString::number(w));
                    QMetaObject::invokeMethod(popup, "close");
                    until([&] { return !popup || !popup->property("visible").toBool(); }, 1000);
                }
        }
        if (code != u"en") { // Cambiare lingua a programma aperto: niente resta in quella di prima.
            auto visit = [&](const QString &name) { wait(80); for (const auto &t : leftovers(code, grafite.theme().danger())) problems << QString("cambio di lingua, %1: resta «%2»").arg(name, t); };
            c.setSetting("language", "en");
            for (const auto &name : pages) { page(name); visit(name); }
            for (const char *id : {"manual:1", "epic:Full"}) {
                call(current, "openGame", QLatin1String(id));
                for (int tab = 0; tab < tabs(); ++tab) {
                    tabItem()->setProperty("index", tab);
                    visit(id);
                }
            }
            for (const auto &name : pages) { // con la pagina già aperta
                c.setSetting("language", code);
                page(name);
                wait(80);
                c.setSetting("language", "en");
                visit(name);
            }
            c.setSetting("language", code);
        }
        size(1280, 820);
        grafite.theme().edit();
        page("library");
        look("editor-temi");
        grafite.theme().cancelEdit();
        proFullScreen(look, size);
    }
    problems.removeDuplicates();
    for (const auto &p : problems) std::cout << "      " << p.toStdString() << std::endl;
    check(problems.isEmpty(), "tutti i testi ci stanno");
    return conclude();
}
