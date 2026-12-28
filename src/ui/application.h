#pragma once
#include "core/translator.h"
#include "ui/controller.h"
#include "ui/discover.h"
#include "ui/extras.h"
#include "ui/themecontroller.h"
#include "ui/toolbox.h"
#include "ui/tray.h"

#include <QQmlApplicationEngine>
#include <QThreadPool>

class QQuickWindow;

namespace grafite {

// Mette insieme dati, tema, lingua e finestra. La usano sia il programma sia le prove dell'interfaccia.
class Application : public QObject {
    Q_OBJECT
public:
    Application(const QString &dataDir, const QString &home, QObject *parent = nullptr);
    ~Application() override;
    bool load();
    void start(); // prima scansione, o configurazione guidata
    QQuickWindow *window() const;
    Controller &controller() { return m_controller; }
    ThemeController &theme() { return m_theme; }
    Extras &extras() { return m_extras; }
    Discover &discover() { return m_discover; }
    Toolbox &toolbox() { return m_toolbox; }
    Tray &tray() { return m_tray; }
    void show();                                             // riporta la finestra davanti, ovunque sia finita
    void announce(const QString &title, const QString &text); // una novità: nella barra di sistema, o nella finestra
    void dress(const QTime &now);                            // il tema del giorno o quello della notte
    ProModule &pro() { return *m_pro; }

private:
    void setLanguage(const QString &code);
    bool isNight(const QTime &now) const;

    Controller m_controller;
    Extras m_extras{m_controller};
    Discover m_discover{m_controller};
    Toolbox m_toolbox{m_controller};
    Tray m_tray{m_controller};
    QTimer m_minute;
    QTime m_clock; // l'ora dell'ultimo controllo
    QString m_worn;
    ThemeController m_theme;
    std::unique_ptr<ProModule> m_pro;
    JsonTranslator m_translator;
    QThreadPool m_artPool;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};

} // namespace grafite
