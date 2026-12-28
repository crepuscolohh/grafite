#include "ui/application.h"

#include "ui/imageproviders.h"

#include <QCoreApplication>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>

namespace grafite {

static bool isWithin(const QTime &now, const QTime &from, const QTime &to) { // anche a cavallo della mezzanotte
    return from.isValid() && to.isValid() && (from <= to ? now >= from && now < to : now >= from || now < to);
}

Application::Application(const QString &dataDir, const QString &home, QObject *parent)
    : QObject(parent), m_controller(dataDir, home), m_theme(QStringLiteral(":/themes"), dataDir + QStringLiteral("/themes")) {
    m_artPool.setMaxThreadCount(qBound(2, QThread::idealThreadCount() / 2, 6));
    setLanguage(m_controller.language());
    dress(QTime::currentTime());
    // Di notte si sceglie il tema della notte: quello del giorno resta com'era.
    connect(&m_theme, &ThemeController::selected, this, [this](const QString &id) {
        m_worn = id;
        m_controller.setSetting(isNight(m_clock) ? QStringLiteral("nightTheme") : QStringLiteral("theme"), id);
    });
    connect(&m_controller, &Controller::settingsChanged, this, [this] { dress(m_clock); });
    m_minute.setInterval(30000);
    connect(&m_minute, &QTimer::timeout, this, [this] { dress(QTime::currentTime()); });
    connect(&m_discover, &Discover::announce, this, &Application::announce);
    connect(&m_tray, &Tray::openRequested, this, &Application::show);
    connect(&m_theme, &ThemeController::message, &m_controller, &Controller::message);
    connect(&m_extras, &Extras::themeChosen, this, [this] { m_worn.clear(); dress(m_clock); });
    connect(&m_controller, &Controller::languageChanged, this, &Application::setLanguage);
    m_pro = makePro(*this);
    m_controller.setPro(*m_pro);
}

Application::~Application() {
    m_engine.reset(); // prima la finestra, poi gli oggetti che usa
    m_artPool.clear();
    m_artPool.waitForDone(); // Qt elimina il provider più tardi: i disegni in corso vanno aspettati qui
    QCoreApplication::removeTranslator(&m_translator);
}

void Application::setLanguage(const QString &code) {
    QCoreApplication::removeTranslator(&m_translator);
    // I testi di Pro hanno i loro file; quelli messi a mano nella cartella dei dati hanno la precedenza su tutti.
    if (m_translator.loadAll(code, {QStringLiteral(":/pro/i18n"), QStringLiteral(":/i18n"), m_controller.dataDir() + QStringLiteral("/i18n")}))
        QCoreApplication::installTranslator(&m_translator);
    m_controller.stores().setLanguage(code);
    if (m_engine) {
        m_engine->retranslate();
        emit m_controller.libraryChanged();
        emit m_controller.currentChanged();
        emit m_theme.changed();
        emit m_theme.themesChanged();
    }
}

bool Application::load() {
    if (QQuickStyle::name() != u"Basic") // si può scegliere una volta sola per processo
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    m_engine = std::make_unique<QQmlApplicationEngine>();
    m_engine->addImageProvider(QStringLiteral("art"), new ArtProvider(m_artPool));
    m_engine->addImageProvider(QStringLiteral("icon"), new IconProvider);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "App", &m_controller);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Theme", &m_theme);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Stores", &m_controller.stores());
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Extras", &m_extras);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Discover", &m_discover);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Toolbox", &m_toolbox);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Tray", &m_tray);
    qmlRegisterSingletonInstance("Grafite", 1, 0, "Pro", &m_pro->status());
    m_pro->registerTypes(*m_engine);
    m_engine->load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    return !m_engine->rootObjects().isEmpty();
}

void Application::start() {
    if (m_controller.firstRun())
        m_controller.detect();
    else
        m_controller.rescan();
    m_controller.stores().start();
    m_extras.start();
    m_discover.start();
    m_tray.follow();
    m_minute.start();
    m_pro->start();
}

void Application::show() {
    auto *w = window();
    if (!w)
        return;
    if (!w->isVisible() || w->visibility() == QWindow::Minimized)
        w->show(), w->setWindowStates(w->windowStates() & ~Qt::WindowMinimized);
    w->raise();
    w->requestActivate();
}

void Application::announce(const QString &title, const QString &text) {
    if (!m_tray.announce(title, text))
        emit m_controller.message(QStringLiteral("%1: %2").arg(title, text));
}

bool Application::isNight(const QTime &now) const {
    const auto s = const_cast<Controller &>(m_controller).settings();
    return !s[QStringLiteral("nightTheme")].toString().isEmpty() &&
           isWithin(now, QTime::fromString(s[QStringLiteral("nightFrom")].toString(), QStringLiteral("HH:mm")), QTime::fromString(s[QStringLiteral("nightTo")].toString(), QStringLiteral("HH:mm")));
}

void Application::dress(const QTime &now) {
    m_clock = now;
    const QString id = isNight(now) ? m_controller.settings()[QStringLiteral("nightTheme")].toString()
                                    : m_controller.database().setting(QStringLiteral("theme"), QStringLiteral("grafite"));
    if (id == m_worn || m_theme.editing())
        return;
    m_worn = id;
    m_theme.wear(id);
}

QQuickWindow *Application::window() const {
    return m_engine && !m_engine->rootObjects().isEmpty() ? qobject_cast<QQuickWindow *>(m_engine->rootObjects().first()) : nullptr;
}

} // namespace grafite
