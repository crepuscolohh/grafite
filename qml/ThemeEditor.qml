import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Pannello laterale: ogni modifica si vede subito su tutta la finestra.
Rectangle {
    id: root
    color: Theme.sidebar
    Rectangle { width: 1; height: parent.height; color: Theme.border }

    component Amount: Column {
        id: amount
        property string label
        property string shown
        property alias from: bar.from
        property alias to: bar.to
        property real value
        signal moved(real value)
        width: parent.width; spacing: 2
        Item { width: parent.width; height: 20; Txt { text: amount.label } Txt { text: amount.shown; soft: true; anchors.right: parent.right } }
        Slider {
            id: bar
            width: parent.width; height: 26; value: amount.value
            Accessible.name: amount.label
            onMoved: amount.moved(value)
            background: Rectangle { y: 12; width: bar.width; height: 2; color: Theme.border }
            handle: Rectangle { x: bar.visualPosition * (bar.width - 16); y: 5; width: 16; height: 16; radius: 8; color: Theme.text; border.width: bar.visualFocus ? 2 : 0; border.color: Theme.accent }
        }
    }

    Flickable {
        anchors { fill: parent; margins: 20; rightMargin: 6; bottomMargin: 76 }
        contentHeight: column.height; clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Scroll {}
        Column {
            id: column
            width: parent.width - 14; spacing: 16
            Txt { text: qsTr("Edit the theme"); size: 20; font.weight: Font.DemiBold }
            Field { id: nameField; width: parent.width; placeholderText: qsTr("Theme name"); text: Theme.builtin ? qsTr("My %1").arg(Theme.name) : Theme.name }
            Column {
                width: parent.width; spacing: 6
                Repeater {
                    model: Theme.palette
                    Item {
                        id: row
                        required property var modelData
                        width: parent.width; height: 36
                        AbstractButton {
                            id: swatch
                            width: 30; height: 30; anchors.verticalCenter: parent.verticalCenter
                            Accessible.name: row.modelData.label
                            onClicked: Theme.pickColor(row.modelData.key)
                            background: Rectangle { radius: 15; color: row.modelData.color; border.width: swatch.visualFocus ? 3 : 1; border.color: swatch.visualFocus ? Theme.accent : Theme.muted }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                        Txt { text: row.modelData.label; wrapMode: Text.Wrap; lineHeight: 0.95; anchors { left: swatch.right; leftMargin: 12; right: hex.left; rightMargin: 8; verticalCenter: parent.verticalCenter } }
                        Field { id: hex; width: 96; height: 32; anchors { right: parent.right; verticalCenter: parent.verticalCenter } value: row.modelData.color; onEdited: text => Theme.setColor(row.modelData.key, text) }
                    }
                }
            }
            Repeater { model: Theme.warnings; Txt { required property string modelData; text: modelData; color: Theme.danger; size: 13; width: parent.width; wrapMode: Text.Wrap } }
            Amount { label: qsTr("Rounded corners"); from: 0; to: 24; value: Theme.radius; shown: Theme.radius + " px"; onMoved: v => Theme.set("radius", Math.round(v)) }
            Amount { label: qsTr("Text size"); from: 0.8; to: 1.5; value: Theme.fontScale; shown: Math.round(Theme.fontScale * 100) + "%"; onMoved: v => Theme.set("fontScale", Math.round(v * 20) / 20) }
            Setting { label: qsTr("Font"); Field { width: parent.width; value: Theme.font; placeholderText: qsTr("The system font"); onEdited: text => Theme.set("font", text) } }
            Setting {
                label: qsTr("Background picture")
                Row {
                    spacing: 8
                    Btn { text: Theme.picture ? qsTr("Change…") : qsTr("Choose…"); onClicked: Theme.pickPicture() }
                    Btn { visible: !!Theme.picture; text: qsTr("Remove"); flat: true; onClicked: Theme.set("picture", "") }
                }
            }
            Amount { visible: !!Theme.picture; label: qsTr("Picture strength"); from: 0; to: 1; value: Theme.pictureOpacity; shown: Math.round(Theme.pictureOpacity * 100) + "%"; onMoved: v => Theme.set("pictureOpacity", v) }
        }
    }
    Row {
        anchors { right: parent.right; bottom: parent.bottom; margins: 20 }
        spacing: 10
        Btn { text: qsTr("Cancel"); flat: true; onClicked: Theme.cancelEdit() }
        Btn { text: qsTr("Save the theme"); primary: true; enabled: !!nameField.text.trim(); onClicked: { forceActiveFocus(); Theme.saveEdit(nameField.text) } }
    }
}
