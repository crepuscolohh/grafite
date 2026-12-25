import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

ScrollBar {
    id: control
    padding: 2
    minimumSize: 0.06
    contentItem: Rectangle {
        implicitWidth: 6; implicitHeight: 6; radius: 3
        color: Theme.muted
        opacity: control.size >= 1 ? 0 : control.pressed ? 0.9 : control.active || control.hovered ? 0.6 : 0.25
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }
}
