import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

TextArea {
    id: control
    property string value
    signal edited(string text)
    text: value
    onValueChanged: if (text !== value) text = value
    onActiveFocusChanged: if (!activeFocus && text !== value) edited(text)
    Component.onDestruction: if (text !== value) edited(text)
    padding: 12
    wrapMode: TextEdit.Wrap
    textFormat: TextEdit.PlainText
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
    }
}
