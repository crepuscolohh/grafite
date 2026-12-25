import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

MenuItem {
    id: control
    property string iconName
    property bool danger: false
    property bool marked: false
    implicitHeight: visible ? Math.round(34 * Theme.fontScale) : 0
    height: implicitHeight
    contentItem: Row {
        spacing: 10
        leftPadding: 6
        opacity: control.enabled ? 1 : 0.45
        Icon { name: control.iconName; visible: control.iconName; size: 16; color: control.danger ? Theme.danger : Theme.muted; anchors.verticalCenter: parent.verticalCenter }
        Txt { text: control.text; color: control.danger ? Theme.danger : Theme.text; anchors.verticalCenter: parent.verticalCenter }
    }
    arrow: Icon { name: "back"; rotation: 180; size: 14; color: Theme.muted; visible: control.subMenu; x: control.width - 22; anchors.verticalCenter: parent.verticalCenter }
    indicator: Icon { name: "check"; size: 16; visible: control.marked; x: control.width - 24; anchors.verticalCenter: parent.verticalCenter }
    background: Rectangle { color: control.highlighted ? Theme.raised : "transparent"; radius: Math.max(0, Theme.radius - 2) }
}
