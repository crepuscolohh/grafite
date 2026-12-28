#pragma once
#include "ui/controller.h"

#include <QMenu>
#include <QSystemTrayIcon>

namespace grafite {

// L'icona nella barra di sistema: chiudendo la finestra Grafite resta lì, con i giochi recenti a portata di mano.
// In QML si chiama Tray.
class Tray : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT) // alcuni desktop non la mostrano
    Q_PROPERTY(bool on READ on NOTIFY changed)
public:
    explicit Tray(Controller &app, QObject *parent = nullptr);
    ~Tray() override;

    static bool available() { return QSystemTrayIcon::isSystemTrayAvailable(); }
    bool on() const { return m_icon != nullptr; }
    void follow();                                             // l'opzione, dopo ogni cambiamento
    bool announce(const QString &title, const QString &text);  // falso = non c'è l'icona
    QMenu &menu() { fill(); return m_menu; }

signals:
    void changed();
    void openRequested();
    void suggestRequested();
    void quitRequested();

private:
    void fill();

    Controller &m_app;
    QMenu m_menu;
    QTimer m_soon;
    std::unique_ptr<QSystemTrayIcon> m_icon;
};

} // namespace grafite
