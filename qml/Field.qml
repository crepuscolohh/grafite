import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Campo di testo che avvisa solo quando il valore è stato davvero cambiato.
TextField {
    id: control
    property string value
    property string iconName
    signal edited(string text)

    text: value
    onValueChanged: if (text !== value) text = value
    onEditingFinished: if (text !== value) edited(text)
    implicitHeight: Math.round(36 * Theme.fontScale)
    leftPadding: iconName ? 36 : 12; rightPadding: 12
    font.pixelSize: Math.round(14 * Theme.fontScale)
    color: Theme.text
    placeholderTextColor: Theme.muted
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    selectByMouse: true
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.accent : Theme.border
        Icon { visible: control.iconName; name: control.iconName; color: Theme.muted; x: 11; anchors.verticalCenter: parent.verticalCenter }
    }
}
