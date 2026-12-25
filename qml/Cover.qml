import QtQuick
import Grafite 1.0

// Immagine di un gioco. Il colore vuol dire "pronto": se non si può giocare diventa grigia.
Image {
    property string kind: "cover"
    property string file
    property string icon
    property string title
    property bool ready: true
    property int corner: Theme.radius
    // Misure a scatti: ridimensionando la finestra l'immagine si adatta, senza essere ricaricata ogni volta.
    readonly property bool wide: kind === "hero"
    readonly property int pixelWidth: Math.ceil(width * Screen.devicePixelRatio / (wide ? 320 : 60)) * (wide ? 320 : 60)
    readonly property int pixelHeight: wide ? Math.ceil(height * Screen.devicePixelRatio / 80) * 80 : Math.round(pixelWidth * 1.5)
    asynchronous: true
    fillMode: wide ? Image.PreserveAspectCrop : Image.Stretch
    sourceSize: Qt.size(pixelWidth, pixelHeight)
    source: width > 0 && height > 0 ? App.imageSource(kind, file, icon, title, Math.round(corner * pixelWidth / width), !ready, Theme.paper, Theme.ink) : ""
}
