#pragma once
#include "core/translator.h"
#include "ui/controller.h"
#include "ui/extras.h"
#include "ui/themecontroller.h"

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
    ProModule &pro() { return *m_pro; }

private:
    void setLanguage(const QString &code);

    Controller m_controller;
    Extras m_extras{m_controller};
    ThemeController m_theme;
    std::unique_ptr<ProModule> m_pro;
    JsonTranslator m_translator;
    QThreadPool m_artPool;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};

} // namespace grafite
