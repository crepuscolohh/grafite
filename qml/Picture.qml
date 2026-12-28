import QtQuick
import Grafite 1.0

// Un'immagine che arriva dalla rete, con un fondo finché non c'è.
Rectangle {
    property alias source: image.source
    color: Theme.surface; clip: true
    Image { id: image; anchors.fill: parent; asynchronous: true; fillMode: Image.PreserveAspectCrop; opacity: status === Image.Ready ? 1 : 0; Behavior on opacity { NumberAnimation { duration: 150 } } }
}
