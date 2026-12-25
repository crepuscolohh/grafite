#pragma once
#include <QHash>
#include <QTranslator>

namespace grafite {

// Le traduzioni sono semplici JSON, quindi per aggiungere una lingua non servono altri strumenti:
//   { "Play": "Gioca", "%n game(s)": { "one": "%n gioco", "other": "%n giochi" } }
// Il nome del file è il codice della lingua. Le forme sono due: bastano per le lingue in cui il plurale è uno solo.
class JsonTranslator : public QTranslator {
public:
    using QTranslator::QTranslator;
    bool loadJson(const QString &path); // sostituisce quello che c'era
    // I testi di una lingua da più cartelle, uno sopra l'altro; se la lingua non c'è, quelli in inglese.
    bool loadAll(const QString &code, const QStringList &folders);
    bool isEmpty() const override { return m_text.isEmpty(); }
    QString translate(const char *context, const char *source, const char *disambiguation, int n) const override;

private:
    bool add(const QString &path);
    struct Entry {
        QString one, other;
    };
    QHash<QByteArray, Entry> m_text;
    bool m_zeroIsOne = false; // in francese e in portoghese si dice "0 gioco"
};

} // namespace grafite
