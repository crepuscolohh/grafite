import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Pulsante: `primary` per l'azione principale, `flat` per quelle secondarie.
AbstractButton {
    id: control
    property string iconName
    property bool primary: false
    property bool flat: false
    property bool danger: false
    property string tip
    readonly property color ink: primary ? Theme.accentText : danger ? Theme.danger : Theme.text

    implicitHeight: Math.round(36 * Theme.fontScale)
    implicitWidth: text ? contentItem.implicitWidth + 2 * (primary ? 20 : 14) : implicitHeight
    opacity: enabled ? 1 : 0.45
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Button
    Accessible.name: text || tip

    contentItem: Item {
        implicitWidth: row.implicitWidth
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Icon {
                visible: control.iconName; name: control.iconName; color: control.ink
                anchors.verticalCenter: parent.verticalCenter
            }
            Txt {
                visible: control.text; text: control.text; color: control.ink
                font.weight: control.primary ? Font.DemiBold : Font.Medium
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    background: Rectangle {
        radius: Theme.radius
        color: control.primary ? Theme.accent : control.flat ? "transparent" : Theme.raised
        Rectangle { // reazione a puntatore e pressione, valida per ogni tema
            anchors.fill: parent; radius: parent.radius
            color: control.primary ? Theme.accentText : Theme.text
            opacity: control.down ? 0.18 : control.hovered ? 0.09 : 0
        }
        Rectangle {
            anchors.fill: parent; anchors.margins: -3; radius: parent.radius + 3
            color: "transparent"; border.width: 2; border.color: Theme.accent
            visible: control.visualFocus
        }
    }
    ToolTip.visible: tip && hovered
    ToolTip.delay: 600
    ToolTip.text: tip
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
