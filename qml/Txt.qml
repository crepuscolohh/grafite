import QtQuick
import Grafite 1.0

Text {
    property real size: 14
    property bool soft: false
    color: soft ? Theme.muted : Theme.text
    font.pixelSize: Math.round(size * Theme.fontScale)
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    verticalAlignment: Text.AlignVCenter
    textFormat: Text.PlainText
}
