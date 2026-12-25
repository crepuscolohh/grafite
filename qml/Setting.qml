import QtQuick
import Grafite 1.0

// Etichetta, spiegazione e, sotto, il controllo.
Column {
    property string label
    property string hint
    default property alias content: slot.data
    width: parent ? parent.width : 400
    spacing: 6
    Txt { text: parent.label; font.weight: Font.Medium; width: parent.width; wrapMode: Text.Wrap }
    Txt { visible: text; text: parent.hint; soft: true; size: 13; width: parent.width; wrapMode: Text.Wrap }
    Item { id: slot; width: parent.width; height: childrenRect.height }
}
