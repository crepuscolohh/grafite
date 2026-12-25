import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Row {
    id: root
    property var names: []
    property int index: 0
    spacing: 22
    Repeater {
        model: root.names
        AbstractButton {
            id: tab
            required property string modelData
            required property int index
            implicitWidth: caption.implicitWidth
            implicitHeight: Math.round(38 * Theme.fontScale)
            Accessible.role: Accessible.PageTab
            Accessible.name: modelData
            onClicked: root.index = index
            contentItem: Txt { id: caption; text: tab.modelData; size: 15; soft: root.index !== tab.index; font.weight: Font.Medium }
            background: Item {
                Rectangle { width: parent.width; height: 2; anchors.bottom: parent.bottom; color: Theme.accent; visible: root.index === tab.index }
                Rectangle { anchors.fill: parent; anchors.margins: -4; radius: Theme.radius; color: "transparent"; border.width: 2; border.color: Theme.accent; visible: tab.visualFocus }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
}
