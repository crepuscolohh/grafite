#pragma once
#include <QStringList>

namespace grafite {

// Divide come una shell POSIX (virgolette e barre rovesciate), senza espandere niente.
// Una virgoletta non chiusa arriva fino alla fine del testo.
QStringList splitWords(const QString &text);
QString quoteWord(const QString &word);
QString joinWords(const QStringList &words);

} // namespace grafite
