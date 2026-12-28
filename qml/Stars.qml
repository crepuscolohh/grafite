import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Un voto da una a cinque stelle. Premere di nuovo la stessa lo toglie.
Row {
    id: root
    property int rating: 0
    signal picked(int rating)
    spacing: 2
    Repeater {
        model: 5
        AbstractButton {
            id: star
            required property int index
            width: 28; height: Math.round(36 * Theme.fontScale)
            hoverEnabled: true
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("%n star(s)", "", index + 1)
            onClicked: root.picked(root.rating === index + 1 ? 0 : index + 1)
            contentItem: Item { Icon { anchors.centerIn: parent; size: 20; name: star.index < root.rating ? "star-full" : "star"; color: star.index < root.rating || star.hovered ? Theme.text : Theme.muted } }
            background: Rectangle { color: "transparent"; radius: Theme.radius; border.width: star.visualFocus ? 2 : 0; border.color: Theme.accent }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
}
