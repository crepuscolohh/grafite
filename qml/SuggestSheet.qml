import QtQuick
import Grafite 1.0

// Cosa gioco? Si dice quanto tempo si ha, e Grafite propone un gioco dicendo perché.
Sheet {
    id: root
    signal openGame(string id)
    property int minutes: 60
    property int turn: 0
    property var pick: ({})
    function start() { turn = 0; look(); open() }
    function look() { pick = Extras.suggest(minutes, turn) }
    title: qsTr("How long do you have?")
    width: Math.min(parent.width - 48, 640)
    Column {
        width: parent.width; spacing: 20
        Flow {
            width: parent.width; spacing: 8
            Repeater {
                model: [{ m: 20, t: qsTr("20 minutes") }, { m: 60, t: qsTr("An hour") }, { m: 120, t: qsTr("Two hours") }, { m: 0, t: qsTr("As long as I like") }]
                Btn { required property var modelData; text: modelData.t; primary: root.minutes === modelData.m; onClicked: { root.minutes = modelData.m; root.turn = 0; root.look() } }
            }
        }
        Row {
            visible: !!root.pick.id
            width: parent.width; spacing: 22
            Cover { id: art; width: 150; height: 225; file: root.pick.cover || ""; icon: root.pick.icon || ""; title: root.pick.title || "" }
            Column {
                width: parent.width - art.width - 22; spacing: 8
                Txt { width: parent.width; wrapMode: Text.Wrap; text: root.pick.title || ""; size: 26; font.weight: Font.DemiBold; maximumLineCount: 4 }
                Txt { width: parent.width; wrapMode: Text.Wrap; text: root.pick.why || ""; size: 16; soft: true }
                Item { width: 1; height: 8 }
                Btn { text: qsTr("Open its page"); flat: true; onClicked: { root.close(); root.openGame(root.pick.id) } }
            }
        }
        Txt { visible: !root.pick.id; width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("No game is ready to play. Install or add one, then come back here.") }
    }
    buttons: [
        Btn { text: qsTr("Close"); flat: true; onClicked: root.close() },
        Btn { visible: (root.pick.count || 0) > 1; text: qsTr("Another one"); iconName: "refresh"; onClicked: { ++root.turn; root.look() } },
        Btn { visible: !!root.pick.id; text: qsTr("Play"); iconName: "play"; primary: true; onClicked: { root.close(); App.play(root.pick.id) } }
    ]
}
