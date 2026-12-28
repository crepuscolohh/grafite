#pragma once
#include "core/themes.h"

#include <QObject>
#include <QVariantList>
#include <functional>

namespace grafite {

// Il tema in uso, come lo vede il QML. Durante la modifica tutta la finestra mostra la bozza.
class ThemeController : public QObject {
    Q_OBJECT
#define GRAFITE_COLOR(name) Q_PROPERTY(QColor name READ name NOTIFY changed)
    GRAFITE_COLOR(background) GRAFITE_COLOR(sidebar) GRAFITE_COLOR(surface) GRAFITE_COLOR(raised) GRAFITE_COLOR(border)
    GRAFITE_COLOR(text) GRAFITE_COLOR(muted) GRAFITE_COLOR(accent) GRAFITE_COLOR(accentText) GRAFITE_COLOR(danger)
#undef GRAFITE_COLOR
    // I colori del tema scelto, anche quando se ne mostrano altri: servono alle copertine, che altrimenti si ridisegnerebbero tutte.
    Q_PROPERTY(QColor paper READ paper NOTIFY changed)
    Q_PROPERTY(QColor ink READ ink NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(QString font READ font NOTIFY changed)
    Q_PROPERTY(double fontScale READ fontScale NOTIFY changed)
    Q_PROPERTY(QString picture READ picture NOTIFY changed)
    Q_PROPERTY(double pictureOpacity READ pictureOpacity NOTIFY changed)
    Q_PROPERTY(QString currentId READ currentId NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(bool builtin READ builtin NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(QVariantList palette READ palette NOTIFY changed)
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY changed)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY themesChanged)

public:
    ThemeController(QString builtinDir, QString userDir, QObject *parent = nullptr);

    QColor background() const { return m_shown.colors[QStringLiteral("background")]; }
    QColor sidebar() const { return m_shown.colors[QStringLiteral("sidebar")]; }
    QColor surface() const { return m_shown.colors[QStringLiteral("surface")]; }
    QColor raised() const { return m_shown.colors[QStringLiteral("raised")]; }
    QColor border() const { return m_shown.colors[QStringLiteral("border")]; }
    QColor text() const { return m_shown.colors[QStringLiteral("text")]; }
    QColor muted() const { return m_shown.colors[QStringLiteral("muted")]; }
    QColor accent() const { return m_shown.colors[QStringLiteral("accent")]; }
    QColor accentText() const { return m_shown.colors[QStringLiteral("accentText")]; }
    QColor danger() const { return m_shown.colors[QStringLiteral("danger")]; }
    QColor paper() const { return m_active.colors[QStringLiteral("raised")]; }
    QColor ink() const { return m_active.colors[QStringLiteral("text")]; }
    // Per mostrare il tema scelto con altri colori, senza cambiarlo. Vuoto = così com'è.
    using Recolor = std::function<Theme(const Theme &)>;
    void setRecolor(Recolor recolor) { m_recolor = std::move(recolor); refresh(); }
    int radius() const { return m_active.radius; }
    QString font() const { return m_active.font; }
    double fontScale() const { return m_active.fontScale; }
    QString picture() const { return m_active.background; }
    double pictureOpacity() const { return m_active.backgroundOpacity; }
    QString currentId() const { return m_currentId; }
    QString name() const { return shownName(m_active); }
    bool builtin() const { return m_active.builtin; }
    bool editing() const { return m_editing; }
    QVariantList palette() const;
    QStringList warnings() const;
    static QString shownName(const Theme &theme); // i temi inclusi hanno il nome tradotto
    QVariantList themes() const;

    Q_INVOKABLE void select(const QString &id);
    void wear(const QString &id); // lo mostra senza ricordarlo come scelta
    Q_INVOKABLE void edit();
    Q_INVOKABLE void setColor(const QString &key, const QString &color);
    Q_INVOKABLE void set(const QString &property, const QVariant &value);
    Q_INVOKABLE bool saveEdit(const QString &name);
    Q_INVOKABLE void cancelEdit();
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void pickColor(const QString &key);
    Q_INVOKABLE void pickPicture();
    Q_INVOKABLE void importTheme();
    Q_INVOKABLE void exportTheme(const QString &id);

signals:
    void changed();
    void themesChanged();
    void selected(const QString &id); // da ricordare
    void message(const QString &text);

private:
    void applyFont();
    void refresh(); // ricalcola i colori mostrati e avvisa

    ThemeStore m_store;
    Theme m_active, m_shown; // il tema scelto, e quello che si vede
    Recolor m_recolor;
    QString m_currentId;
    bool m_editing = false;
};

} // namespace grafite
