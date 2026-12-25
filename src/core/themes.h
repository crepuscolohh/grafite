#pragma once
#include <QColor>
#include <QList>
#include <QMap>
#include <QString>
#include <optional>

namespace grafite {

struct Theme {
    QString id; // nome del file senza .json
    QString name;
    QString author;
    QMap<QString, QColor> colors; // contiene sempre tutte le chiavi di themeColorKeys()
    int radius = 6;
    QString font;           // vuoto = il carattere di sistema
    double fontScale = 1.0;
    QString background;     // immagine dietro la libreria, facoltativa
    double backgroundOpacity = 0.15;
    bool builtin = false;
};

const QStringList &themeColorKeys();
// I colori mancanti vengono dal tema predefinito; i valori fuori scala vengono limitati.
std::optional<Theme> parseTheme(const QByteArray &json, QString *error = nullptr);
QByteArray serializeTheme(const Theme &theme);
// Contrasto WCAG, da 1 a 21. Il testo normale dovrebbe arrivare a 4,5.
double contrast(const QColor &a, const QColor &b);

class ThemeStore {
public:
    ThemeStore(QString builtinDir, QString userDir);
    void reload();
    const QList<Theme> &all() const { return m_themes; }
    const Theme &byId(const QString &id) const; // il tema predefinito se è sconosciuto
    // Assegna un id libero se manca o se nasconderebbe un tema incluso.
    std::optional<QString> save(Theme theme);
    bool remove(const QString &id);
    std::optional<QString> importFile(const QString &path, QString *error);
    bool exportFile(const QString &id, const QString &path) const;

private:
    QString m_builtinDir, m_userDir;
    QList<Theme> m_themes;
};

} // namespace grafite
