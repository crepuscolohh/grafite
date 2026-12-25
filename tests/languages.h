#pragma once
// La prova delle lingue guarda ogni parte dell'interfaccia. Quelle di Grafite Pro le aggiunge il suo codice, se c'è.
#include "ui_common.h"

using Look = std::function<void(const QString &where)>;
using Size = std::function<void(int width, int height)>;

void proBefore(Application &grafite);                          // prima di aprire la finestra
QStringList proPages();                                        // le sue pagine
void proOn(Application &grafite);
void proFill(Application &grafite, const QString &gameId);     // qualcosa da mostrare
QQuickItem *padView(QQuickWindow *window);                     // ciò che copre tutta la finestra, se c'è
void proFullScreen(const Look &look, const Size &size);
