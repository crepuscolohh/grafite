import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

AbstractButton {
    id: control
    property string iconName
    property int count: -1
    property string tag // al posto del numero
    property bool current: false
    signal menuRequested()
    width: parent ? parent.width : 200
    implicitHeight: Math.round(34 * Theme.fontScale)
    hoverEnabled: true
    Accessible.role: Accessible.PageTab
    Accessible.name: text
    background: Rectangle {
        radius: Theme.radius
        color: control.current ? Theme.raised : control.hovered ? Theme.surface : "transparent"
        border.width: control.visualFocus ? 2 : 0; border.color: Theme.accent
    }
    contentItem: Item {
        Icon { id: glyph; name: control.iconName; size: 17; x: 10; color: control.current ? Theme.text : Theme.muted; anchors.verticalCenter: parent.verticalCenter }
        Txt {
            anchors { left: glyph.right; leftMargin: 10; right: number.visible ? number.left : parent.right; rightMargin: number.visible ? 6 : 10; verticalCenter: parent.verticalCenter }
            text: control.text
            font.weight: control.current ? Font.DemiBold : Font.Normal
        }
        Txt { id: number; visible: control.count >= 0 || control.tag; text: control.tag || control.count; soft: true; size: 13; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } }
    }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: control.menuRequested() }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
