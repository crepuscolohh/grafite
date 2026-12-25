import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Una delle strade possibili: icona, nome e spiegazione, larga quanto la finestra di dialogo.
AbstractButton {
    id: way
    property string iconName
    property string hint
    width: parent.width; implicitHeight: 68
    opacity: enabled ? 1 : 0.5
    Accessible.name: text
    background: Rectangle { radius: Theme.radius; color: way.hovered ? Theme.raised : "transparent"; border.width: way.visualFocus ? 2 : 1; border.color: way.visualFocus ? Theme.accent : Theme.border }
    contentItem: Item {
        Icon { id: glyph; name: way.iconName; size: 22; x: 16; anchors.verticalCenter: parent.verticalCenter }
        Column {
            anchors { left: glyph.right; leftMargin: 16; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 2
            Txt { text: way.text; font.weight: Font.Medium }
            Txt { text: way.hint; soft: true; size: 13; width: parent.width }
        }
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
