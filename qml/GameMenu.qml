import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Azioni su un gioco, uguali dalla libreria e dalla sua pagina.
Dropdown {
    id: menu
    property var game: ({})
    property bool fromPage: false
    signal removeRequested(var game)
    signal collectionRequested(string id)
    signal uninstallRequested(var game)
    signal diagnosisRequested(string id)
    readonly property bool steam: game.kind === 2
    readonly property bool busy: !!Stores.tasks[game.id]
    readonly property bool managed: !!game.store && game.availability !== 2

    function show(id) { App.currentId = id; game = App.current; popup() }

    Entry { text: menu.game.running ? qsTr("Stop") : menu.game.availability === 2 ? qsTr("Install") : qsTr("Play"); iconName: menu.game.running ? "stop" : "play"; enabled: menu.game.availability !== 1 && !menu.busy; onTriggered: menu.game.running ? App.stop(menu.game.id) : App.play(menu.game.id) }
    Entry { text: menu.game.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites"); iconName: menu.game.favorite ? "heart-full" : "heart"; onTriggered: App.update(menu.game.id, "favorite", !menu.game.favorite) }
    Dropdown {
        id: statuses
        title: qsTr("Status")
        Entry { text: qsTr("To play"); marked: menu.game.status === 1; onTriggered: App.update(menu.game.id, "status", 1) }
        Entry { text: qsTr("Playing"); marked: menu.game.status === 2; onTriggered: App.update(menu.game.id, "status", 2) }
        Entry { text: qsTr("Finished"); marked: menu.game.status === 3; onTriggered: App.update(menu.game.id, "status", 3) }
        Entry { text: qsTr("Given up"); marked: menu.game.status === 4; onTriggered: App.update(menu.game.id, "status", 4) }
        Entry { text: qsTr("No status"); marked: !menu.game.status; onTriggered: App.update(menu.game.id, "status", 0) }
    }
    Dropdown {
        id: collections
        title: qsTr("Collections")
        Instantiator {
            model: App.collections.filter(c => !c.smart)
            delegate: Entry {
                required property var modelData
                text: modelData.name
                marked: menu && menu.game && (menu.game.collections || []).indexOf(modelData.id) >= 0 || false
                onTriggered: App.setInCollection(menu.game.id, modelData.id, !marked)
            }
            onObjectAdded: (index, object) => collections.insertItem(index, object)
            onObjectRemoved: (index, object) => collections.removeItem(object)
        }
        Entry { text: qsTr("New collection…"); iconName: "plus"; onTriggered: menu.collectionRequested(menu.game.id) }
    }
    Entry { text: qsTr("Update"); iconName: "download"; visible: menu.managed && !!menu.game.updatable; enabled: !menu.busy; onTriggered: Stores.update(menu.game.id) }
    Entry { text: qsTr("Check the game's files"); iconName: "check"; visible: menu.managed; enabled: !menu.busy && !menu.game.running && menu.game.availability === 0; onTriggered: Stores.verify(menu.game.id) }
    Entry { text: qsTr("Why does it not start?"); iconName: "wrench"; visible: !menu.steam; enabled: !menu.game.running && menu.game.availability !== 2; onTriggered: menu.diagnosisRequested(menu.game.id) }
    Entry { text: qsTr("Open the game's folder"); iconName: "folder"; enabled: !!menu.game.installDir; onTriggered: App.openPath(menu.game.installDir) }
    Entry { text: qsTr("Add to the applications menu"); iconName: "window"; onTriggered: App.createShortcut(menu.game.id) }
    Entry { text: qsTr("Show in Steam"); iconName: "library"; visible: menu.steam; onTriggered: App.openInSteam(menu.game.id) }
    Entry { text: menu.game.hidden ? qsTr("Show in the library again") : qsTr("Hide"); iconName: "hidden"; onTriggered: App.update(menu.game.id, "hidden", !menu.game.hidden) }
    Entry { text: qsTr("Uninstall with Steam"); iconName: "trash"; visible: menu.steam && menu.game.availability === 0; onTriggered: App.uninstall(menu.game.id) }
    Entry { text: qsTr("Uninstall…"); iconName: "trash"; visible: menu.managed; enabled: !menu.busy && !menu.game.running; onTriggered: menu.uninstallRequested(menu.game) }
    Entry { text: qsTr("Remove from the library"); iconName: menu.game.store ? "close" : "trash"; danger: true; enabled: !menu.game.running && !menu.busy; onTriggered: menu.removeRequested(menu.game) }
}
