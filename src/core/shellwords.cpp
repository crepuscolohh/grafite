#include "core/shellwords.h"

#include <QRegularExpression>

namespace grafite {

QStringList splitWords(const QString &text) {
    QStringList out;
    QString word;
    bool inWord = false;
    QChar quote;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (quote == u'\'') {
            if (c == u'\'') quote = {};
            else word += c;
        } else if (quote == u'"') {
            if (c == u'"') quote = {};
            else if (c == u'\\' && i + 1 < text.size() && QStringView(u"\"\\$`").contains(text[i + 1])) word += text[++i];
            else word += c;
        } else if (c == u'\'' || c == u'"') {
            quote = c;
            inWord = true;
        } else if (c == u'\\' && i + 1 < text.size()) {
            word += text[++i];
            inWord = true;
        } else if (c.isSpace()) {
            if (inWord) out << word;
            word.clear();
            inWord = false;
        } else {
            word += c;
            inWord = true;
        }
    }
    if (inWord)
        out << word;
    return out;
}

QString quoteWord(const QString &word) {
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_@%+=:,./-]+$"));
    if (safe.match(word).hasMatch())
        return word;
    QString w = word;
    return u'\'' + w.replace(u'\'', QLatin1String("'\\''")) + u'\'';
}

QString joinWords(const QStringList &words) {
    QStringList out;
    for (const auto &w : words)
        out << quoteWord(w);
    return out.join(u' ');
}

} // namespace grafite
