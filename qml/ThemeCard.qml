import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Anteprima di un tema: una finestra in miniatura con i suoi colori.
AbstractButton {
    id: control
    required property var modelData
    readonly property var c: modelData.colors
    readonly property bool current: Theme.currentId === modelData.id
    width: 168; height: 138
    Accessible.role: Accessible.RadioButton
    Accessible.name: modelData.name
    Accessible.checked: current
    onClicked: Theme.select(modelData.id)
    background: null
    contentItem: Column {
        spacing: 8
        Rectangle {
            width: 168; height: 104; radius: 8; color: control.c.background; clip: true
            border.width: control.current || control.visualFocus ? 2 : 1
            border.color: control.current || control.visualFocus ? Theme.accent : Theme.border
            Rectangle { x: 2; y: 2; width: 40; height: 100; radius: 6; color: control.c.sidebar
                Column { x: 7; y: 12; spacing: 7; Repeater { model: 4; Rectangle { required property int index; width: index ? 22 : 26; height: 4; radius: 2; color: index ? control.c.muted : control.c.text } } } }
            Row { x: 52; y: 14; spacing: 7; Repeater { model: 3; Rectangle { width: 28; height: 42; radius: Math.min(control.modelData.radius / 2, 8); color: control.c.raised } } }
            Rectangle { x: 52; y: 70; width: 44; height: 16; radius: Math.min(control.modelData.radius / 2, 8); color: control.c.accent
                Rectangle { anchors.centerIn: parent; width: 22; height: 4; radius: 2; color: control.c.accentText } }
            Rectangle { x: 102; y: 76; width: 40; height: 4; radius: 2; color: control.c.muted }
        }
        Txt { text: control.modelData.name; width: 168; font.weight: control.current ? Font.DemiBold : Font.Normal }
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
