import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// I giochi di Lutris, Heroic, Bottles, e quelli aggiunti a mano dentro Steam.
Sheet {
    id: root
    property var out: ({}) // quelli da lasciare fuori, per id
    readonly property var games: [].concat(...Toolbox.foreign.map(l => l.games.map(g => Object.assign({ from: l.name }, g))))
    readonly property var chosen: games.filter(g => !g.known && !out[g.id]).map(g => g.id)
    readonly property var stuck: Toolbox.foreign.filter(l => l.left > 0)
    function start() { out = {}; Toolbox.lookElsewhere(); open() }
    function flip(id) { const copy = Object.assign({}, out); copy[id] = !copy[id]; out = copy }
    title: Toolbox.searching ? qsTr("Looking in the other launchers…") : games.length ? qsTr("%n game(s) found", "", games.length) : qsTr("Nothing to bring in")
    width: Math.min(parent.width - 48, 640)
    Column {
        width: parent.width; spacing: 14
        Txt {
            width: parent.width; wrapMode: Text.Wrap; soft: true
            text: root.games.length ? qsTr("They keep their Windows files, arguments and hours. The other launcher is only read, and keeps working as before.") : qsTr("Grafite looks for Lutris, Heroic, Bottles, and games you added to Steam by hand.")
        }
        ListView {
            visible: root.games.length > 0
            width: parent.width; height: Math.min(contentHeight, root.parent ? root.parent.height - 320 : 360)
            clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Scroll {}
            model: root.games
            delegate: Item {
                id: row
                required property var modelData
                readonly property bool on: !modelData.known && !root.out[modelData.id]
                width: ListView.view.width - 10; height: 48
                Btn { id: tick; width: 30; height: 30; anchors.verticalCenter: parent.verticalCenter; enabled: !row.modelData.known; iconName: row.on ? "check" : ""; primary: row.on; tip: row.on ? qsTr("Leave out") : qsTr("Include"); onClicked: root.flip(row.modelData.id) }
                Column {
                    anchors { left: tick.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                    opacity: row.on ? 1 : 0.55
                    Txt { width: parent.width; text: row.modelData.title; font.weight: Font.Medium }
                    Txt { width: parent.width; soft: true; size: 13; elide: Text.ElideMiddle; text: row.modelData.known ? qsTr("Already in the library") : [row.modelData.from, row.modelData.played, row.modelData.path].filter(t => t).join(", ") }
                }
            }
        }
        Txt { visible: root.stuck.length > 0; width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: qsTr("Not included, because they start only from their own store or their file is missing: %1. For Epic, GOG and Amazon, connect the store in Grafite.").arg(root.stuck.map(l => l.name + " (" + l.left + ")").join(", ")) }
    }
    buttons: [
        Btn { text: root.games.length ? qsTr("Cancel") : qsTr("Close"); flat: true; onClicked: root.close() },
        Btn { visible: root.games.length > 0; primary: true; enabled: root.chosen.length > 0; text: qsTr("Add %n game(s)", "", root.chosen.length); onClicked: { Toolbox.bringIn(root.chosen); root.close() } }
    ]
}
