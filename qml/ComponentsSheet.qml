import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Pezzi di Windows che alcuni giochi danno per scontati. Li aggiunge winetricks, che li scarica da Microsoft.
Sheet {
    id: root
    property string gameId
    property var items: []
    readonly property bool possible: App.tools.winetricks || App.tools.umu
    function show(id) { gameId = id; items = Toolbox.components(id); open() }
    title: qsTr("Windows components")
    width: Math.min(parent.width - 48, 660)
    Column {
        width: parent.width; spacing: 14
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: root.possible ? qsTr("Add one only if the game asks for it, or does not work without it. Winetricks downloads them from their makers, and their licences apply.") : qsTr("Winetricks is needed for this. Install the package named winetricks, then come back here.") }
        ListView {
            width: parent.width; height: Math.min(contentHeight, root.parent ? root.parent.height - 270 : 380)
            clip: true; spacing: 6; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Scroll {}
            model: root.items
            delegate: Item {
                id: item
                required property var modelData
                width: ListView.view.width - 10; height: Math.max(words.height + 10, 44)
                Column {
                    id: words
                    anchors { left: parent.left; right: add.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
                    Txt { text: item.modelData.id; font.weight: Font.Medium }
                    Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: item.modelData.about }
                }
                Btn { id: add; anchors { right: parent.right; verticalCenter: parent.verticalCenter } enabled: root.possible && !item.modelData.have; iconName: item.modelData.have ? "check" : ""; text: item.modelData.have ? qsTr("Added") : qsTr("Add"); onClicked: { root.close(); Extras.applyFix(root.gameId, 3, item.modelData.id) } }
            }
        }
    }
    buttons: [ Btn { text: qsTr("Close"); primary: true; onClicked: root.close() } ]
}
