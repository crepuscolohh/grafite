import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Sheet {
    id: root
    signal importRequested()
    property var found: []
    readonly property bool reviewing: found.length > 0
    readonly property int chosen: found.filter(f => f.selected).length
    readonly property var installer: found.length === 1 && found[0].installer ? found[0] : null

    function start() { found = []; open() }
    function review(list) { if (!list.length) return; found = list; if (!opened) open() }
    function change(index, field, value) { const copy = found.slice(); copy[index] = Object.assign({}, copy[index]); copy[index][field] = value; found = copy }

    width: Math.min(parent.width - 48, reviewing ? 640 : 520)
    title: installer ? qsTr("This looks like an installer") : reviewing ? qsTr("%n game(s) found", "", found.length) : qsTr("Add a game")

    Column {
        visible: !root.reviewing
        width: parent.width; spacing: 10
        Way { text: qsTr("Choose a file"); iconName: "plus"; hint: qsTr("Linux program, AppImage, Windows .exe or ROM"); onClicked: root.review(App.chooseFiles()) }
        Way { text: qsTr("Run a Windows installer"); iconName: "download"; hint: qsTr("For games that come as setup.exe or .msi"); onClicked: { root.close(); App.chooseInstaller() } }
        Way { text: qsTr("Look inside a folder"); iconName: "folder"; hint: qsTr("Finds the games in every subfolder"); onClicked: root.review(App.chooseFolder()) }
        Way { text: qsTr("From another launcher"); iconName: "library"; hint: qsTr("Lutris, Heroic, Bottles, or games added to Steam by hand"); onClicked: { root.close(); root.importRequested() } }
        Txt { text: qsTr("You can also drop files and folders anywhere in the window."); soft: true; size: 13; width: parent.width; wrapMode: Text.Wrap; topPadding: 4 }
    }

    Column {
        visible: root.reviewing
        width: parent.width; spacing: 14
        Txt {
            visible: !!root.installer; width: parent.width; wrapMode: Text.Wrap; soft: true
            text: qsTr("Run it to install the game: Grafite adds the installed game for you. If the file is the game itself, add it as it is.")
        }
        ListView {
            id: list
            width: parent.width; height: Math.min(contentHeight, 380)
            clip: true; spacing: 6; boundsBehavior: Flickable.StopAtBounds
            model: root.found.length
            ScrollBar.vertical: Scroll {}
            delegate: Item {
                id: row
                required property int index
                readonly property var item: root.found[index] || ({})
                width: list.width - 10; height: 62
                Btn {
                    id: tick
                    width: 30; height: 30; anchors.verticalCenter: parent.verticalCenter
                    iconName: row.item.selected ? "check" : ""; primary: !!row.item.selected
                    tip: row.item.selected ? qsTr("Leave out") : qsTr("Include")
                    onClicked: root.change(row.index, "selected", !row.item.selected)
                }
                Column {
                    anchors { left: tick.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 3; opacity: row.item.selected ? 1 : 0.5
                    Field { width: parent.width; height: 34; value: row.item.title || ""; onEdited: text => root.change(row.index, "title", text) }
                    Txt { width: parent.width; size: 12; soft: true; elide: Text.ElideMiddle; text: row.item.known ? qsTr("Already in the library") : (row.item.path || "") }
                }
            }
        }
    }

    buttons: [
        Btn { text: root.reviewing ? qsTr("Cancel") : qsTr("Close"); flat: true; onClicked: root.close() },
        Btn { visible: !!root.installer; text: qsTr("Add as it is"); onClicked: { App.add(root.found); root.close() } },
        Btn { visible: !!root.installer; text: qsTr("Run the installer"); primary: true; onClicked: { App.runInstaller(root.installer.path); root.close() } },
        Btn {
            visible: root.reviewing && !root.installer; primary: true; enabled: root.chosen > 0
            text: qsTr("Add %n game(s)", "", root.chosen)
            onClicked: { forceActiveFocus(); App.add(root.found); root.close() }
        }
    ]
}
