import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Rectangle {
    id: root
    property string page
    signal go(string section)
    signal settings()
    signal downloads()
    signal connectStore()
    signal addGame()
    signal pad()
    signal stats()
    signal album()
    signal wishes()
    signal free()
    signal storage()
    signal suggest()
    signal newCollection()
    signal editCollection(var collection)
    color: Theme.sidebar

    function focusSearch() { search.forceActiveFocus(); search.selectAll() }

    component Heading: Txt { soft: true; size: 13; leftPadding: 10; topPadding: 18; bottomPadding: 6 }
    component Section: NavItem {
        property string section
        current: (root.page === "library" || root.page === "game") && App.games.section === section
        onClicked: root.go(section)
    }

    Field {
        id: search
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        iconName: "search"
        placeholderText: qsTr("Search")
        Accessible.name: qsTr("Search the library")
        onTextEdited: { App.games.search = text; root.go(App.games.section) }
        Keys.onEscapePressed: { text = ""; App.games.search = "" }
    }

    Flickable {
        id: flick
        anchors { left: parent.left; right: parent.right; top: search.bottom; bottom: footer.top; margins: 14; bottomMargin: 6 }
        contentHeight: column.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Scroll {}
        Column {
            id: column
            width: flick.width
            spacing: 1
            Section { section: "all"; text: qsTr("All games"); iconName: "library"; count: App.counts["all"] }
            Section { section: "favorites"; text: qsTr("Favorites"); iconName: "heart"; count: App.counts["favorites"] }
            Section { section: "recent"; text: qsTr("Recently played"); iconName: "clock"; count: App.counts["recent"] }
            Section { section: "ready"; text: qsTr("Ready to play"); iconName: "play"; count: App.counts["ready"] }
            NavItem {
                visible: Stores.downloads.length > 0 || Stores.list.some(s => s.signedIn)
                text: qsTr("Downloads"); iconName: "download"; count: Stores.downloads.length + Stores.updates.length
                current: root.page === "downloads"
                onClicked: root.downloads()
            }
            NavItem { text: qsTr("What shall I play?"); iconName: "dice"; onClicked: root.suggest() }
            NavItem { text: qsTr("Free games"); iconName: "gift"; current: root.page === "free"; onClicked: root.free() }
            NavItem { text: qsTr("Disk space"); iconName: "disk"; current: root.page === "storage"; onClicked: root.storage() }
            NavItem { visible: Pro.included; text: qsTr("Wishlist"); iconName: "bookmark"; tag: Pro.active ? "" : "Pro"; current: root.page === "wishes"; onClicked: root.wishes() }
            NavItem { visible: Pro.included; text: qsTr("Statistics"); iconName: "stats"; tag: Pro.active ? "" : "Pro"; current: root.page === "stats"; onClicked: root.stats() }
            NavItem { visible: Pro.included; text: qsTr("Album"); iconName: "image"; tag: Pro.active ? "" : "Pro"; current: root.page === "album"; onClicked: root.album() }
            NavItem { visible: Pro.included; text: qsTr("Controller mode"); iconName: "gamepad"; tag: Pro.active ? "" : "Pro"; onClicked: root.pad() }
            Section { section: "hidden"; text: qsTr("Hidden"); iconName: "hidden"; count: App.counts["hidden"]; visible: count > 0 || current }

            Heading { text: qsTr("Where they come from") }
            Section { section: "source:0"; text: App.sourceName(0); iconName: "store"; count: App.counts["source:0"]; visible: count > 0 || current }
            Repeater {
                model: Stores.list
                Section {
                    required property var modelData
                    section: "source:" + modelData.source
                    text: modelData.name; iconName: "store"; count: App.counts[section]
                    visible: modelData.signedIn || count > 0 || current
                }
            }
            Section { section: "source:1"; text: qsTr("Applications menu"); iconName: "window"; count: App.counts["source:1"]; visible: count > 0 || current }
            Section { section: "source:2"; text: qsTr("Added by you"); iconName: "person"; count: App.counts["source:2"] }
            NavItem { visible: Stores.list.some(s => !s.signedIn && !s.obstacle); text: qsTr("Connect a store"); iconName: "plus"; onClicked: root.connectStore() }

            Item {
                width: parent.width; height: heading.height
                Heading { id: heading; text: qsTr("Collections") }
                Btn {
                    flat: true; iconName: "plus"; tip: qsTr("New collection"); width: 28; height: 28
                    anchors { right: parent.right; rightMargin: 2; bottom: parent.bottom }
                    onClicked: root.newCollection()
                }
            }
            Repeater {
                model: App.collections
                Section {
                    required property var modelData
                    section: "collection:" + modelData.id
                    text: modelData.name; iconName: modelData.smart ? "filter" : "tag"; count: modelData.count
                    onMenuRequested: root.editCollection(modelData)
                }
            }
            Txt {
                visible: !App.collections.length
                text: qsTr("Group games your way: co-op, to finish, for the weekend.")
                soft: true; size: 13; wrapMode: Text.Wrap; width: parent.width; leftPadding: 10; rightPadding: 10
            }
        }
    }

    Row {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
        spacing: 8
        Btn { text: qsTr("Add a game"); iconName: "plus"; width: parent.width - gear.width - 8; onClicked: root.addGame() }
        Btn { id: gear; iconName: "settings"; tip: qsTr("Settings"); flat: root.page !== "settings"; onClicked: root.settings() }
    }
}
