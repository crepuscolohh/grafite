import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Perché non parte? Le cause riconosciute nel registro dell'ultimo avvio, ognuna con il suo rimedio.
Sheet {
    id: root
    signal logRequested(string id)
    property string gameId
    property string gameTitle
    property var found: []
    function show(id) { gameId = id; App.currentId = id; gameTitle = App.current.title || ""; found = Extras.diagnose(id); open() }
    function fixName(f) { return ["", qsTr("Change this and try"), qsTr("Switch and try"), qsTr("Add them"), qsTr("Allow it and try"), qsTr("Make new ones and try"), qsTr("Choose the file…"), qsTr("Copy the command")][f] }
    function apply(finding) {
        if (finding.fix === 5) { again.finding = finding; again.open(); return }
        run(finding)
    }
    function run(finding) {
        const ready = Extras.applyFix(gameId, finding.fix, finding.value)
        if (finding.fix !== 7) close()
        if (ready) App.play(gameId)
    }
    title: found.length ? qsTr("Why %1 does not start").arg(gameTitle) : qsTr("No known problem found")
    width: Math.min(parent.width - 48, 680)
    Column {
        width: parent.width; spacing: 16
        Txt {
            width: parent.width; wrapMode: Text.Wrap; soft: true
            text: root.found.length ? qsTr("Found in the log of the last run and in its settings. Start from the first.")
                                    : qsTr("The log of the last run has none of the problems Grafite knows. If the game did not open, read the log: the last lines usually say why.")
        }
        ListView {
            visible: root.found.length > 0
            width: parent.width; height: Math.min(contentHeight, root.parent ? root.parent.height - 300 : 400)
            clip: true; spacing: 10; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Scroll {}
            model: root.found.length
            delegate: Rectangle {
                id: card
                required property int index
                readonly property var item: root.found[index] || ({})
                width: ListView.view.width - 10; height: inside.height + 32; radius: Theme.radius; color: Theme.background
                Column {
                    id: inside
                    x: 16; y: 16; width: parent.width - 32; spacing: 8
                    Txt { width: parent.width; wrapMode: Text.Wrap; text: card.item.title || ""; size: 16; font.weight: Font.DemiBold }
                    Txt { width: parent.width; wrapMode: Text.Wrap; text: card.item.about || "" }
                    Txt { visible: card.item.fix === 7; width: parent.width; wrapMode: Text.WrapAnywhere; text: card.item.value || ""; font.family: "monospace"; size: 13 }
                    Txt { visible: text; width: parent.width; wrapMode: Text.WrapAnywhere; maximumLineCount: 2; text: card.item.clue || ""; font.family: "monospace"; size: 12; soft: true }
                    Btn { visible: !!card.item.fix; primary: card.index === 0; text: root.fixName(card.item.fix || 0); onClicked: root.apply(card.item) }
                }
            }
        }
    }
    buttons: [
        Btn { visible: !root.gameId.startsWith("steam:"); text: qsTr("Show the log"); flat: true; onClicked: { root.close(); root.logRequested(root.gameId) } },
        Btn { text: qsTr("Close"); primary: !root.found.length; onClicked: root.close() }
    ]
    Sheet {
        id: again
        property var finding: ({})
        title: qsTr("Make new Windows files for this game?")
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("The current ones go to the trash, and may contain saved games: you can take them back from there.") }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: again.close() },
            Btn { text: qsTr("Move them and try"); primary: true; onClicked: { again.close(); root.run(again.finding) } }
        ]
    }
}
