import QtQuick
import Grafite 1.0

// Quanto manca. Con percent < 0 resta vuota: meglio di un numero inventato.
Rectangle {
    property real percent: -1
    property bool paused: false
    implicitHeight: 4
    radius: height / 2
    color: Theme.raised
    Rectangle {
        width: Math.max(0, Math.min(1, parent.percent / 100)) * parent.width
        height: parent.height; radius: parent.radius
        color: parent.paused ? Theme.muted : Theme.accent
        Behavior on width { NumberAnimation { duration: 200 } }
    }
}
