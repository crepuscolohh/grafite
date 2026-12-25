import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Grafite 1.0

// Finestra di dialogo: titolo, contenuto, pulsanti in basso a destra.
Popup {
    id: control
    property string title
    property alias buttons: buttonRow.data
    default property alias content: body.data
    property int bodyHeight: body.childrenRect.height

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 24
    width: Math.min(parent.width - 48, 520)
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Math.min(Theme.radius * 1.5, 24) }
    T.Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    contentItem: Column {
        spacing: 18
        Txt { text: control.title; size: 20; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap }
        Item { id: body; width: parent.width; height: control.bodyHeight }
        Row { id: buttonRow; spacing: 10; anchors.right: parent.right }
    }
}
