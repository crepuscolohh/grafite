#include "languages.h"

void proBefore(Application &) {}
QStringList proPages() { return {}; }
void proOn(Application &) {}
void proFill(Application &, const QString &) {}
QQuickItem *padView(QQuickWindow *) { return nullptr; }
void proFullScreen(const Look &, const Size &) {}
