#include "ui/tray.h"

#include <QApplication>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;

Tray::Tray(Controller &app, QObject *parent) : QObject(parent), m_app(app) {
    m_soon.setSingleShot(true);
    m_soon.setInterval(300);
    connect(&m_soon, &QTimer::timeout, this, &Tray::fill);
    connect(&app, &Controller::settingsChanged, this, &Tray::follow);
    // Il menu lo mostra il desktop, che non sempre avvisa prima di aprirlo: va tenuto pronto.
    for (auto signal : {&Controller::libraryChanged, &Controller::activeChanged})
        connect(&app, signal, this, [this] { if (m_icon) m_soon.start(); });
}

Tray::~Tray() = default;

void Tray::follow() {
    const bool wanted = m_app.settings()[u"tray"_s].toBool() && available();
    if (wanted == on())
        return;
    if (wanted) {
        m_icon = std::make_unique<QSystemTrayIcon>(QApplication::windowIcon());
        m_icon->setToolTip(u"Grafite"_s);
        m_icon->setContextMenu(&m_menu);
        connect(m_icon.get(), &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason why) {
            if (why == QSystemTrayIcon::Trigger || why == QSystemTrayIcon::DoubleClick)
                emit openRequested();
        });
        connect(m_icon.get(), &QSystemTrayIcon::messageClicked, this, &Tray::openRequested);
        fill();
        m_icon->show();
    } else {
        m_icon.reset();
    }
    QGuiApplication::setQuitOnLastWindowClosed(!wanted);
    emit changed();
}

bool Tray::announce(const QString &title, const QString &text) {
    if (!m_icon)
        return false;
    m_icon->showMessage(title, text, QApplication::windowIcon());
    return true;
}

void Tray::fill() {
    m_menu.clear();
    m_menu.addAction(tr("Open Grafite"), this, &Tray::openRequested);
    m_menu.addAction(tr("What shall I play?"), this, &Tray::suggestRequested);
    m_menu.addSeparator();
    const auto running = m_app.active();
    for (const auto &a : running)
        m_menu.addAction(tr("Stop %1").arg(a.toMap()[u"title"_s].toString()), this, [this, id = a.toMap()[u"id"_s].toString()] { m_app.stop(id); });
    QList<Game> recent;
    for (const auto &g : m_app.library().games())
        if (!g.hidden && g.lastPlayed && g.availability == Availability::Installed && !m_app.launcher().isActive(g.id))
            recent << g;
    std::sort(recent.begin(), recent.end(), [](const Game &a, const Game &b) { return a.lastPlayed > b.lastPlayed; });
    for (const auto &g : recent.mid(0, 6))
        m_menu.addAction(QString(g.title).replace(u'&', u"&&"_s), this, [this, id = g.id] { m_app.play(id); });
    m_menu.addSeparator();
    m_menu.addAction(tr("Quit"), this, &Tray::quitRequested);
}

} // namespace grafite
