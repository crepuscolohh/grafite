import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Gli obiettivi di un gioco di Steam, letti da ciò che Steam ha già scaricato.
Setting {
    id: root
    property bool whole: false
    readonly property var data: Discover.achievements
    readonly property var list: data.list || []
    visible: list.length > 0
    label: qsTr("Achievements")
    Column {
        width: Math.min(parent.width, 640); spacing: 12
        Txt { text: qsTr("%1 of %2").arg(root.data.got || 0).arg(root.data.total || 0) }
        Bar { width: parent.width; height: 6; percent: 100 * (root.data.got || 0) / (root.data.total || 1) }
        Repeater {
            model: root.whole ? root.list : root.list.slice(0, 4)
            Item {
                id: row
                required property var modelData
                width: parent.width; height: words.height
                Icon { id: cup; y: 2; name: "trophy"; color: row.modelData.got ? Theme.text : Theme.muted }
                Column {
                    id: words
                    anchors { left: cup.right; leftMargin: 12; right: date.left; rightMargin: 12 }
                    Txt { width: parent.width; wrapMode: Text.Wrap; text: row.modelData.name; soft: !row.modelData.got; font.weight: Font.Medium }
                    Txt { visible: text; width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: row.modelData.about }
                }
                Txt { id: date; anchors.right: parent.right; soft: true; size: 13; text: row.modelData.when }
            }
        }
        Btn { visible: root.list.length > 4; flat: true; text: root.whole ? qsTr("Show fewer") : qsTr("Show all"); onClicked: root.whole = !root.whole }
    }
}
