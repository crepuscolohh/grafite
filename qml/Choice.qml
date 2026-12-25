import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Menu a tendina. `options` è un elenco di { id, name }.
ComboBox {
    id: control
    property var options: []
    property var value
    signal picked(var id)

    model: options
    textRole: "name"
    currentIndex: options.findIndex(o => o.id === value)
    onActivated: index => picked(options[index].id)
    implicitHeight: Math.round(36 * Theme.fontScale)
    implicitWidth: 220
    font.pixelSize: Math.round(14 * Theme.fontScale)

    contentItem: Txt { text: control.displayText; leftPadding: 12; rightPadding: 30 }
    indicator: Icon { name: "down"; size: 16; color: Theme.muted; x: control.width - 26; anchors.verticalCenter: parent.verticalCenter }
    background: Rectangle {
        radius: Theme.radius
        color: control.hovered ? Qt.tint(Theme.raised, Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.07)) : Theme.raised
        border.width: control.visualFocus ? 2 : 0; border.color: Theme.accent
    }
    delegate: ItemDelegate {
        id: entry
        required property var modelData
        required property int index
        width: ListView.view.width
        height: Math.round(34 * Theme.fontScale)
        highlighted: control.highlightedIndex === index
        contentItem: Txt { text: entry.modelData.name; font.weight: control.currentIndex === entry.index ? Font.DemiBold : Font.Normal }
        background: Rectangle { color: entry.highlighted ? Theme.raised : "transparent"; radius: Math.max(0, Theme.radius - 2) }
    }
    popup: Popup {
        y: control.height + 4
        width: Math.max(control.width, 200)
        height: Math.min(contentItem.implicitHeight + 10, 320)
        padding: 5
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollBar.vertical: Scroll {}
        }
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
    }
}
