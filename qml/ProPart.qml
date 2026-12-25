import QtQuick
import Grafite 1.0

// Il posto di una parte di Grafite Pro. Se questa copia non la contiene resta vuoto, e non occupa spazio.
Loader {
    property string part
    property var host          // chi la ospita: la parte lo trova nella sua proprietà `host`
    property var values: ({})  // altre proprietà con cui comincia
    property bool wanted: true
    visible: wanted && !!item && item.shown !== false
    Component.onCompleted: if (Pro.included) setSource("qrc:/pro/qml/" + part + ".qml", Object.assign({ host: host }, values))
}
