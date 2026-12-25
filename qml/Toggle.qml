import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Riga con titolo, spiegazione e interruttore. Tutta la riga è cliccabile.
AbstractButton {
    id: control
    property string hint
    property bool on: false
    signal switched(bool on)
    onClicked: switched(!on)
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    implicitHeight: Math.max(texts.implicitHeight + 16, 44)
    implicitWidth: 320
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.checked: on

    contentItem: Item {
        Column {
            id: texts
            anchors { left: parent.left; right: knob.left; rightMargin: 20; verticalCenter: parent.verticalCenter }
            spacing: 2
            Txt { text: control.text; width: parent.width; wrapMode: Text.Wrap }
            Txt { visible: text; text: control.hint; soft: true; size: 13; width: parent.width; wrapMode: Text.Wrap }
        }
        Rectangle {
            id: knob
            anchors { right: parent.right; rightMargin: 2; verticalCenter: parent.verticalCenter }
            width: 40; height: 22; radius: 11
            color: control.on ? Theme.accent : Theme.raised
            border.width: control.on ? 0 : 1; border.color: Theme.border
            Rectangle {
                width: 16; height: 16; radius: 8; y: 3
                x: control.on ? 21 : 3
                color: control.on ? Theme.accentText : Theme.muted
                Behavior on x { NumberAnimation { duration: 110 } }
            }
            Rectangle {
                anchors.fill: parent; anchors.margins: -3; radius: 14
                color: "transparent"; border.width: 2; border.color: Theme.accent; visible: control.visualFocus
            }
        }
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
