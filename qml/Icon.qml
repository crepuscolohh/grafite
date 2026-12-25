import QtQuick
import Grafite 1.0

Image {
    property string name
    property color color: Theme.text
    property int size: 18
    width: size; height: size
    sourceSize: Qt.size(size * Screen.devicePixelRatio, size * Screen.devicePixelRatio)
    source: name ? "image://icon/" + name + "?" + encodeURIComponent(color.toString()) : ""
}
