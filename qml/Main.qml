import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

ApplicationWindow {
    id: window
    property string page: "library" // library, game, free, storage, downloads, settings, pro, e quelle di Grafite Pro: stats, album, wishes
    readonly property bool pad: !!proWindow.item && proWindow.item.pad // la modalità controller di Pro, che copre tutto
    property alias dialog: problem
    property bool leaving: false
    property var notices: []
    width: 1280; height: 820
    minimumWidth: 900; minimumHeight: 600
    visible: true
    title: "Grafite"
    readonly property var extra: proWindow.item
    color: Theme.background
    palette.window: Theme.background
    palette.windowText: Theme.text
    palette.toolTipBase: Theme.surface
    palette.toolTipText: Theme.text
    palette.text: Theme.text
    palette.highlight: Theme.accent

    function openGame(id) { App.currentId = id; page = "game"; gamePage.contentY = 0 }
    function openLibrary() { page = "library"; library.focusView() }
    function addGame() { addSheet.start() }
    function newCollection() { nameSheet.ask(null, "") }
    function quit() { leaving = true; close(); if (Tray.on) Qt.quit() }

    onActiveChanged: if (active) App.rescanIfStale()
    onClosing: close => {
        if (leaving) return
        if (Tray.on) { close.accepted = false; hide() } // resta nella barra di sistema, e i download continuano
        else if (Stores.currentId) { close.accepted = false; leaveSheet.open() }
    }

    Shortcut { sequence: "Ctrl+K"; enabled: !window.pad && !App.firstRun; onActivated: commands.start() }
    Shortcut { sequence: "Ctrl+F"; enabled: !window.pad; onActivated: sidebar.focusSearch() }
    Shortcut { sequence: "Ctrl+N"; enabled: !window.pad; onActivated: window.addGame() }
    Shortcut { sequence: "Ctrl+,"; enabled: !window.pad; onActivated: window.page = "settings" }
    Shortcut { sequence: "Ctrl+J"; enabled: !window.pad; onActivated: window.page = "downloads" }
    Shortcut { sequence: "F5"; onActivated: App.rescan() }
    Shortcut { sequences: ["Esc", "Alt+Left"]; enabled: !window.pad && window.page !== "library" && !Theme.editing; onActivated: window.openLibrary() }

    Connections {
        target: App
        function onMessage(text) { toast.show(text) }
        function onFailed(title, text, gameId) { problem.title = title || qsTr("Something went wrong"); problem.text = text; problem.gameId = gameId; problem.open() }
        function onInstallerDone(candidates) { addSheet.review(candidates) }
        function onInstallRequested(gameId) { installSheet.start(gameId) }
        function onMinimizeRequested() { if (!window.pad) window.showMinimized() }
        function onCurrentChanged() { if (window.page === "game" && !App.current.id) window.openLibrary() }
    }

    Connections {
        target: Tray
        function onSuggestRequested() { Tray.openRequested(); suggestSheet.start() }
        function onQuitRequested() { window.quit() }
    }
    Connections {
        target: Extras
        function onArrived(candidates) { arrival.found = arrival.found.concat(candidates) }
        function onTransferChanged() { if (Extras.package.games !== undefined && !Extras.transferring && !moveSheet.opened) moveSheet.open() }
    }
    Sidebar {
        id: sidebar
        width: Math.round(236 * Math.max(1, Theme.fontScale * 0.95))
        anchors { left: parent.left; top: parent.top; bottom: playing.top }
        page: window.page
        onGo: section => { App.games.section = section; window.page = "library" }
        onSettings: window.page = "settings"
        onDownloads: window.page = "downloads"
        onConnectStore: connectSheet.start()
        onAddGame: window.addGame()
        onPad: proWindow.item.openPad()
        onStats: window.page = "stats"
        onAlbum: window.page = "album"
        onWishes: window.page = "wishes"
        onFree: window.page = "free"
        onStorage: window.page = "storage"
        onSuggest: suggestSheet.start()
        onNewCollection: proWindow.item ? proWindow.item.newCollection() : window.newCollection()
        onEditCollection: collection => { collectionMenu.collection = collection; collectionMenu.popup() }
    }
    Item {
        id: stage
        anchors { left: sidebar.right; right: editor.left; top: parent.top; bottom: playing.top }
        LibraryPage { id: library; anchors.fill: parent; visible: window.page === "library"; onOpen: id => window.openGame(id); onMenuFor: id => gameMenu.show(id); onAddGame: window.addGame() }
        GamePage {
            id: gamePage; anchors.fill: parent; visible: window.page === "game"
            onBack: window.openLibrary(); onMenuFor: id => gameMenu.show(id)
            onLogRequested: id => logSheet.show(id)
            onCollectionRequested: id => nameSheet.ask(null, id)
            onProRequested: window.page = "pro"
            onDiagnosisRequested: id => diagnosis.show(id)
            onComponentsRequested: id => componentsSheet.show(id)
            onOpenRequested: id => window.openGame(id)
        }
        FreePage { anchors.fill: parent; visible: window.page === "free"; onConnectRequested: connectSheet.start(3) }
        StoragePage { anchors.fill: parent; visible: window.page === "storage"; onOpen: id => window.openGame(id); onMenuFor: id => gameMenu.show(id); onProtonsRequested: protonsSheet.start() }
        ProPart { anchors.fill: parent; part: "WishesPage"; host: window; wanted: window.page === "wishes" }
        ProPart { anchors.fill: parent; part: "StatsPage"; host: window; wanted: window.page === "stats" }
        ProPart { anchors.fill: parent; part: "AlbumPage"; host: window; wanted: window.page === "album" }
        ProPage { anchors.fill: parent; visible: window.page === "pro"; extra: proWindow.item }
        DownloadsPage {
            anchors.fill: parent; visible: window.page === "downloads"
            onOpen: id => window.openGame(id); onConnectRequested: connectSheet.start()
            onCancelRequested: job => { if (job.started) { cancelSheet.job = job; cancelSheet.open() } else Stores.cancel(job.id) }
            onLogRequested: id => logSheet.show(id)
            onProRequested: window.page = "pro"
        }
        SettingsPage {
            anchors.fill: parent; visible: window.page === "settings"; onDeleteTheme: themeSheet.open()
            onConnectStore: source => connectSheet.start(source)
            onOpenPro: window.page = "pro"
            onImportRequested: importSheet.start()
            onProtonsRequested: protonsSheet.start()
            onDisconnectStore: store => { signOutSheet.store = store; signOutSheet.open() }
        }
    }
    ThemeEditor {
        id: editor
        width: Theme.editing ? 330 : 0; visible: Theme.editing
        anchors { right: parent.right; top: parent.top; bottom: playing.top }
    }

    // In gioco adesso, e il download in corso
    Rectangle {
        id: playing
        property int tick: 0
        width: parent.width; height: App.active.length || Stores.currentId ? 56 : 0; anchors.bottom: parent.bottom
        visible: height > 0; color: Theme.surface; clip: true
        Timer { interval: 1000; running: playing.visible; repeat: true; onTriggered: playing.tick++ }
        Rectangle { width: parent.width; height: 1; color: Theme.border }
        Row {
            anchors { left: parent.left; leftMargin: 20; verticalCenter: parent.verticalCenter }
            spacing: 32
            Repeater {
                model: App.active
                Row {
                    id: entry
                    required property var modelData
                    spacing: 12
                    Btn { iconName: "stop"; tip: qsTr("Stop"); anchors.verticalCenter: parent.verticalCenter; onClicked: App.stop(entry.modelData.id) }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        Txt { text: entry.modelData.title; font.weight: Font.Medium; width: Math.min(implicitWidth, 300) }
                        Txt {
                            soft: true; size: 13
                            text: {
                                playing.tick
                                if (entry.modelData.state === 0) return qsTr("Waiting for Steam…")
                                if (entry.modelData.state === 2) return qsTr("Closing…")
                                const s = Math.max(0, Math.floor(Date.now() / 1000 - entry.modelData.startedAt)), two = n => String(n).padStart(2, "0")
                                return (s >= 3600 ? Math.floor(s / 3600) + ":" : "") + two(Math.floor(s / 60) % 60) + ":" + two(s % 60)
                            }
                        }
                    }
                }
            }
        }
    }

    AbstractButton {
        id: downloading
        readonly property var job: Stores.downloads.find(d => d.id === Stores.currentId) || null
        readonly property var task: job && Stores.tasks[job.id] || { percent: -1, text: "", detail: "" }
        visible: !!job
        parent: playing
        width: 340; height: parent.height
        anchors { right: parent.right; rightMargin: 20 }
        Accessible.name: job ? job.title + ", " + task.text : ""
        onClicked: window.page = "downloads"
        contentItem: Item {
            Txt { id: jobTitle; y: 7; anchors { left: parent.left; right: jobText.left; rightMargin: 10 } text: downloading.job ? downloading.job.title : ""; font.weight: Font.Medium }
            Txt { id: jobText; anchors { right: parent.right; baseline: jobTitle.baseline } text: downloading.task.text; soft: true; size: 13 }
            Bar { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: 14 } percent: downloading.task.percent }
        }
        background: Rectangle { color: "transparent"; border.width: downloading.visualFocus ? 2 : 0; border.color: Theme.accent; radius: Theme.radius }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    DropArea {
        id: drop
        anchors.fill: parent
        enabled: !App.firstRun
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: event => addSheet.review(App.inspect(event.urls))
        Rectangle {
            anchors.fill: parent; visible: drop.containsDrag
            color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.92)
            Txt { anchors.centerIn: parent; text: qsTr("Drop to add it to the library"); size: 26; font.weight: Font.DemiBold }
        }
    }

    Rectangle { // un gioco appena scaricato
        id: arrival
        property var found: []
        visible: found.length > 0 && !window.pad && !App.firstRun
        z: 5
        anchors { right: parent.right; rightMargin: 24; bottom: playing.top; bottomMargin: 24 }
        width: 380; height: arrivalText.height + 36; radius: Math.min(Theme.radius * 1.5, 24); color: Theme.surface; border.color: Theme.border
        Accessible.role: Accessible.AlertMessage
        Accessible.name: arrivalTitle.text
        Column {
            id: arrivalText
            x: 18; y: 18; width: parent.width - 36; spacing: 12
            Column {
                width: parent.width; spacing: 3
                Txt { id: arrivalTitle; width: parent.width; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: arrival.found.length === 1 ? qsTr("%1 was just downloaded").arg(arrival.found[0].title) : qsTr("%n file(s) that look like games were just downloaded", "", arrival.found.length) }
                Txt { width: parent.width; soft: true; size: 13; elide: Text.ElideMiddle; text: arrival.found.length === 1 ? arrival.found[0].path : "" ; visible: text }
            }
            Row {
                spacing: 8
                Btn { text: qsTr("Add to the library…"); primary: true; onClicked: { const list = arrival.found; arrival.found = []; addSheet.review(list) } }
                Btn { text: qsTr("Not a game"); flat: true; onClicked: arrival.found = [] }
            }
        }
    }

    GameMenu {
        id: gameMenu
        onDiagnosisRequested: id => diagnosis.show(id)
        onRemoveRequested: game => { removeSheet.game = game; removeSheet.withPrefix = false; removeSheet.open() }
        onCollectionRequested: id => nameSheet.ask(null, id)
        onUninstallRequested: game => { uninstallSheet.game = game; uninstallSheet.withPrefix = false; uninstallSheet.open() }
    }
    Dropdown {
        id: collectionMenu
        property var collection: ({})
        Entry { text: qsTr("Edit the rules…"); iconName: "filter"; visible: !!collectionMenu.collection.smart && Pro.active; onTriggered: proWindow.item.editRules(collectionMenu.collection) }
        Entry { text: qsTr("Rename…"); onTriggered: nameSheet.ask(collectionMenu.collection, "") }
        Entry { text: qsTr("Delete the collection"); danger: true; iconName: "trash"; onTriggered: App.deleteCollection(collectionMenu.collection.id) }
    }
    AddSheet { id: addSheet; onImportRequested: importSheet.start() }
    ImportSheet { id: importSheet }
    ProtonsSheet { id: protonsSheet }
    ComponentsSheet { id: componentsSheet }
    SuggestSheet { id: suggestSheet; onOpenGame: id => window.openGame(id) }
    DiagnosisSheet { id: diagnosis; onLogRequested: id => logSheet.show(id) }
    CommandSheet {
        id: commands
        onOpenGame: id => window.openGame(id)
        actions: [
            { name: qsTr("What shall I play?"), icon: "dice", run: () => suggestSheet.start() },
            { name: qsTr("Add a game"), icon: "plus", run: () => window.addGame() },
            { name: qsTr("All games"), icon: "library", run: () => { App.games.section = "all"; window.openLibrary() } },
            { name: qsTr("Favorites"), icon: "heart", run: () => { App.games.section = "favorites"; window.openLibrary() } },
            { name: qsTr("Downloads"), icon: "download", run: () => window.page = "downloads" },
            { name: qsTr("Free games"), icon: "gift", run: () => window.page = "free" },
            { name: qsTr("Disk space"), icon: "disk", run: () => window.page = "storage" },
            { name: qsTr("Bring in games from other launchers"), icon: "library", run: () => importSheet.start() },
            { name: qsTr("Proton versions"), icon: "wrench", run: () => protonsSheet.start() }
        ].concat(proWindow.item ? proWindow.item.actions : [], [
            { name: qsTr("Look for games now"), icon: "refresh", run: () => App.rescan() },
            { name: qsTr("Connect a store"), icon: "store", run: () => connectSheet.start() },
            { name: qsTr("Settings"), icon: "settings", run: () => window.page = "settings" },
            { name: "Grafite Pro", icon: "key", run: () => window.page = "pro" }
        ], Theme.themes.map(t => ({ name: qsTr("Theme: %1").arg(t.name), icon: "drop", run: () => Theme.select(t.id) })))
    }
    Sheet {
        id: moveSheet
        readonly property var info: Extras.package
        onClosed: if (!Extras.transferring && info.games !== undefined) Extras.forgetLibrary()
        title: qsTr("Add this library to yours?")
        Column {
            width: parent.width; spacing: 12
            Txt {
                width: parent.width; wrapMode: Text.Wrap
                text: moveSheet.info.games === undefined ? "" : [qsTr("%n game(s)", "", moveSheet.info.games), qsTr("%n session(s)", "", moveSheet.info.sessions), qsTr("%n diary entry(ies)", "", moveSheet.info.entries)]
                    .concat(moveSheet.info.saves ? [qsTr("copies of the saves of %n game(s)", "", moveSheet.info.saves)] : []).join(", ") + "."
            }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Saved %1. Nothing you have here is deleted: hours, diary and collections are put together. The games themselves are not in the file, so install them again from their stores.").arg(moveSheet.info.when || "") }
        }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: moveSheet.close() },
            Btn { text: qsTr("Add it"); primary: true; onClicked: { Extras.importLibrary(); moveSheet.close() } }
        ]
    }
    ConnectSheet { id: connectSheet; onConnected: source => { App.games.section = "source:" + source; window.page = "library" } }
    InstallSheet { id: installSheet }
    Sheet {
        id: uninstallSheet
        property var game: ({})
        property bool withPrefix: false
        title: qsTr("Uninstall %1?").arg(game.title || "")
        Column {
            width: parent.width; spacing: 14
            Txt {
                width: parent.width; wrapMode: Text.Wrap; soft: true
                text: uninstallSheet.game.availability === 1 ? qsTr("Its disk is not connected, so its files stay there. Grafite only forgets that the game is installed.")
                    : uninstallSheet.game.source === 4 ? qsTr("This folder is deleted for good, with everything in it. Some games keep saved games there:")
                    : qsTr("The game's files are deleted for good from this folder. Anything else in it stays:")
            }
            Txt { visible: uninstallSheet.game.availability !== 1; width: parent.width; wrapMode: Text.WrapAnywhere; text: uninstallSheet.game.installDir || "" }
            Toggle { visible: !!uninstallSheet.game.ownPrefix; width: parent.width; text: qsTr("Also move its Windows files to the trash"); hint: qsTr("They may contain saved games."); on: uninstallSheet.withPrefix; onSwitched: on => uninstallSheet.withPrefix = on }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("The game stays in your library, with its hours and notes. You can install it again.") }
        }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: uninstallSheet.close() },
            Btn { text: qsTr("Uninstall"); primary: true; onClicked: { uninstallSheet.close(); App.uninstall(uninstallSheet.game.id, uninstallSheet.withPrefix) } }
        ]
    }
    Sheet {
        id: cancelSheet
        property var job: ({})
        readonly property bool fresh: job.action === 0
        title: fresh ? qsTr("Cancel the installation of %1?").arg(job.title || "") : qsTr("Stop working on %1?").arg(job.title || "")
        Txt {
            width: parent.width; wrapMode: Text.Wrap; soft: true
            text: cancelSheet.fresh ? qsTr("What was downloaded so far is deleted. To continue later, pause it instead.") : qsTr("The game may not start until this is finished. To continue later, pause it instead.")
        }
        buttons: [
            Btn { text: qsTr("Go back"); flat: true; onClicked: cancelSheet.close() },
            Btn { text: cancelSheet.fresh ? qsTr("Cancel and delete") : qsTr("Stop"); primary: true; onClicked: { cancelSheet.close(); Stores.cancel(cancelSheet.job.id) } }
        ]
    }
    Sheet {
        id: signOutSheet
        property var store: ({})
        title: qsTr("Sign out of %1?").arg(store.name || "")
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Installed games stay, and so do the ones you played, marked as favorites or put in a collection. The others leave the library until you connect again.") }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: signOutSheet.close() },
            Btn { text: qsTr("Sign out"); primary: true; onClicked: { signOutSheet.close(); Stores.signOut(signOutSheet.store.source) } }
        ]
    }
    Sheet {
        id: leaveSheet
        title: qsTr("A download is in progress")
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("If you close Grafite it stops here, and continues from this point the next time you open it.") }
        buttons: [
            Btn { text: qsTr("Close Grafite"); flat: true; onClicked: { window.leaving = true; window.close() } },
            Btn { text: qsTr("Keep it open"); primary: true; onClicked: leaveSheet.close() }
        ]
    }

    Sheet {
        id: nameSheet
        property var collection: null
        property string gameId
        function ask(existing, game) { collection = existing; gameId = game; name.text = existing ? existing.name : ""; open(); name.forceActiveFocus(); name.selectAll() }
        function done() { if (collection ? App.renameCollection(collection.id, name.text) : App.createCollection(name.text, gameId)) close() }
        title: collection ? qsTr("Rename the collection") : qsTr("New collection")
        width: 420
        Field { id: name; width: parent.width; placeholderText: qsTr("Name"); onAccepted: nameSheet.done() }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: nameSheet.close() },
            Btn { text: nameSheet.collection ? qsTr("Rename") : qsTr("Create"); primary: true; enabled: !!name.text.trim(); onClicked: nameSheet.done() }
        ]
    }
    Sheet {
        id: removeSheet
        property var game: ({})
        property bool withPrefix: false
        title: qsTr("Remove %1 from the library?").arg(game.title || "")
        Column {
            width: parent.width; spacing: 14
            Txt {
                width: parent.width; wrapMode: Text.Wrap; soft: true
                text: qsTr("The game's files stay on the disk. Time played, notes and collections for this game are deleted.")
            }
            Toggle { visible: !!removeSheet.game.ownPrefix; width: parent.width; text: qsTr("Also move its Windows files to the trash"); hint: qsTr("They may contain saved games."); on: removeSheet.withPrefix; onSwitched: on => removeSheet.withPrefix = on }
        }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: removeSheet.close() },
            Btn { text: qsTr("Remove"); primary: true; onClicked: { removeSheet.close(); App.remove(removeSheet.game.id, removeSheet.withPrefix) } }
        ]
    }
    Sheet {
        id: themeSheet
        title: qsTr("Delete the theme %1?").arg(Theme.name)
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("This cannot be undone. Export it first if you may want it back.") }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: themeSheet.close() },
            Btn { text: qsTr("Delete"); primary: true; onClicked: { themeSheet.close(); Theme.remove(Theme.currentId) } }
        ]
    }
    Sheet {
        id: problem
        property string text
        property string gameId
        Txt { width: parent.width; wrapMode: Text.Wrap; text: problem.text }
        buttons: [
            Btn { visible: !!problem.gameId && !problem.gameId.startsWith("steam:"); text: qsTr("Show the log"); flat: true; onClicked: { problem.close(); logSheet.show(problem.gameId) } },
            Btn { visible: !!problem.gameId && !problem.gameId.startsWith("steam:"); text: qsTr("Find out why"); iconName: "wrench"; onClicked: { problem.close(); diagnosis.show(problem.gameId) } },
            Btn { text: qsTr("Close"); primary: true; onClicked: problem.close() }
        ]
    }
    Sheet {
        id: logSheet
        property string text
        property bool download: false
        function show(id) { download = id.startsWith("download:"); text = App.log(id); open() }
        title: download ? qsTr("Log of the download") : qsTr("Log of the last run")
        width: Math.min(parent.width - 80, 860)
        ScrollView {
            width: parent.width; height: Math.min(window.height - 260, 460)
            ScrollBar.vertical: Scroll { parent: logText.parent.parent.parent; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } }
            TextArea {
                id: logText
                readOnly: true; selectByMouse: true; wrapMode: TextEdit.WrapAnywhere; textFormat: TextEdit.PlainText
                text: logSheet.text || qsTr("The log is empty.")
                color: Theme.text; font.family: "monospace"; font.pixelSize: 13; padding: 12
                selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                background: Rectangle { color: Theme.background; radius: Theme.radius }
            }
        }
        buttons: [ Btn { text: qsTr("Close"); primary: true; onClicked: logSheet.close() } ]
    }

    Loader { anchors.fill: parent; active: App.firstRun; source: "Welcome.qml" }
    ProPart { id: proWindow; anchors.fill: parent; part: "WindowPart"; host: window; focus: window.pad }

    Rectangle {
        id: toast
        function show(text) { caption.text = text; opacity = 1; timer.restart() }
        z: 10
        anchors { horizontalCenter: parent.horizontalCenter; bottom: window.pad ? parent.bottom : playing.top; bottomMargin: window.pad ? window.height - height - 28 : 24 } // sopra, dove non copre i pulsanti
        width: Math.min(caption.implicitWidth + 36, window.width - 80); height: caption.height + 22
        radius: Theme.radius; color: Theme.text; opacity: 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: caption.text
        Txt { id: caption; anchors.centerIn: parent; size: window.pad ? Math.max(14, 26 * window.height / 1080) : 14; width: Math.min(implicitWidth, window.width - 116); wrapMode: Text.Wrap; color: Theme.background; font.weight: Font.Medium }
        Timer { id: timer; interval: 4500; onTriggered: toast.opacity = 0 }
    }
}
