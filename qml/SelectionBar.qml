import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Cosa fare con tutti i giochi scelti.
Rectangle {
    id: root
    property var ids: []
    signal all()
    signal done()
    height: 60; color: Theme.surface; border.color: Theme.border; radius: Math.min(Theme.radius * 1.5, 24)
    function act(field, value) { App.updateMany(ids, field, value) }

    Row {
        anchors { left: parent.left; leftMargin: 18; verticalCenter: parent.verticalCenter }
        spacing: 12
        Txt { text: qsTr("%n selected", "", root.ids.length); font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
        Btn { text: qsTr("Select all"); flat: true; onClicked: root.all() }
    }
    Row {
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 6
        Btn { enabled: root.ids.length > 0; iconName: "heart"; tip: qsTr("Add to favorites"); onClicked: root.act("favorite", true) }
        Btn { enabled: root.ids.length > 0; iconName: "check"; tip: qsTr("Set the status"); onClicked: statusMenu.popup() }
        Btn { enabled: root.ids.length > 0; iconName: "tag"; tip: qsTr("Put in a collection"); onClicked: App.collections.some(c => !c.smart) ? collectMenu.popup() : nothing.open() }
        Btn { enabled: root.ids.length > 0; iconName: "hidden"; tip: App.games.section === "hidden" ? qsTr("Show in the library again") : qsTr("Hide"); onClicked: { root.act("hidden", App.games.section !== "hidden"); root.done() } }
        Btn { enabled: root.ids.length > 0; iconName: "trash"; tip: qsTr("Remove from the library"); onClicked: removal.open() }
        Btn { text: qsTr("Done"); primary: true; onClicked: root.done() }
    }
    Dropdown {
        id: statusMenu
        Entry { text: qsTr("To play"); onTriggered: root.act("status", 1) }
        Entry { text: qsTr("Playing"); onTriggered: root.act("status", 2) }
        Entry { text: qsTr("Finished"); onTriggered: root.act("status", 3) }
        Entry { text: qsTr("Given up"); onTriggered: root.act("status", 4) }
        Entry { text: qsTr("No status"); onTriggered: root.act("status", 0) }
    }
    Dropdown {
        id: collectMenu
        Instantiator {
            model: App.collections.filter(c => !c.smart)
            delegate: Entry { required property var modelData; text: modelData.name; iconName: "tag"; onTriggered: App.collectMany(root.ids, modelData.id, true) }
            onObjectAdded: (index, object) => collectMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => collectMenu.removeItem(object)
        }
    }
    Sheet {
        id: nothing
        title: qsTr("There are no collections yet")
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Make one with the plus button next to “Collections”, then come back here.") }
        buttons: [ Btn { text: qsTr("Close"); primary: true; onClicked: nothing.close() } ]
    }
    Sheet {
        id: removal
        title: qsTr("Remove %n game(s) from the library?", "", root.ids.length)
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Their files stay on the disk. Time played, notes and collections for these games are deleted.") }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: removal.close() },
            Btn { text: qsTr("Remove"); primary: true; onClicked: { removal.close(); App.removeMany(root.ids); root.done() } }
        ]
    }
}
