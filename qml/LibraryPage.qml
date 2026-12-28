import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Item {
    id: root
    signal open(string id)
    signal menuFor(string id)
    signal addGame()
    property bool choosing: false // si scelgono più giochi, invece di aprirli
    property var picked: ({})
    readonly property var pickedIds: Object.keys(picked).filter(id => picked[id])
    readonly property bool filtered: Object.keys(App.games.facets).length > 0
    readonly property bool grid: App.settings.view !== "list"
    readonly property int coverWidth: Math.round(slider.pressed ? slider.value : App.settings.coverWidth)
    readonly property bool showBand: App.games.section === "all" && !App.games.search && !filtered && !choosing && !!App.highlight.id && root.height > 520
    readonly property var store: App.games.section.startsWith("source:") ? Stores.list.find(s => "source:" + s.source === App.games.section) || null : null
    readonly property string storeNote: !store ? "" : store.syncing ? qsTr("Reading your games…") : store.problem
    readonly property string title: {
        const s = App.games.section
        if (s === "favorites") return qsTr("Favorites")
        if (s === "recent") return qsTr("Recently played")
        if (s === "ready") return qsTr("Ready to play")
        if (s === "hidden") return qsTr("Hidden")
        if (s.startsWith("source:")) return App.sourceName(parseInt(s.slice(7)))
        if (s.startsWith("collection:")) return (App.collections.find(c => "collection:" + c.id === s) || { name: "" }).name
        return qsTr("All games")
    }

    function flip(id) { const next = Object.assign({}, picked); next[id] = !next[id]; picked = next; choosing = true }
    function pickAll() { const next = {}; for (let i = 0; i < App.games.count; ++i) next[App.games.idAt(i)] = true; picked = next }
    function stopChoosing() { choosing = false; picked = {} }
    function tapped(id, modifiers) { choosing || modifiers & Qt.ControlModifier ? flip(id) : root.open(id) }
    onVisibleChanged: if (!visible) stopChoosing()
    Shortcut { sequence: "Esc"; enabled: root.visible && root.choosing; onActivated: root.stopChoosing() }
    function focusView() { (grid ? gridView : listView).forceActiveFocus() }
    function keys(event, view) {
        const id = App.games.idAt(view.currentIndex)
        if (!id) return
        if (event.key === Qt.Key_Space || (choosing && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter))) {
            root.flip(id)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            event.modifiers & Qt.ControlModifier ? App.play(id) : root.open(id)
            event.accepted = true
        } else if (event.key === Qt.Key_Menu) {
            root.menuFor(id)
            event.accepted = true
        }
    }

    component Band: Item {
        id: band
        readonly property var game: App.highlight
        height: root.showBand ? 236 : 0
        visible: root.showBand
        Cover {
            id: art
            width: parent.width; height: 216; corner: 0
            kind: "hero"; file: band.game.hero || ""; title: band.game.title || ""
        }
        Rectangle { // la sfumatura rende leggibile il titolo su qualunque immagine
            anchors.fill: art
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.1) }
                GradientStop { position: 0.45; color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.45) }
                GradientStop { position: 1; color: Theme.background }
            }
        }
        Row {
            anchors { left: parent.left; leftMargin: 28; bottom: art.bottom; bottomMargin: 18 }
            spacing: 20
            Btn { primary: true; iconName: "play"; text: qsTr("Play"); height: 44; anchors.verticalCenter: parent.verticalCenter; onClicked: App.play(band.game.id) }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Txt {
                    text: band.game.title || ""; size: 26; font.weight: Font.DemiBold; width: Math.min(implicitWidth, band.width - 220)
                    TapHandler { onTapped: root.open(band.game.id) }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
                Txt { text: qsTr("Last played %1, %2 in total").arg(App.when(band.game.lastPlayed || 0)).arg(App.duration(band.game.playSeconds || 0)) }
            }
        }
    }

    component Tick: Rectangle {
        property bool on: false
        width: 28; height: 28; radius: 14
        color: on ? Theme.accent : Qt.rgba(0, 0, 0, 0.55); border.width: on ? 0 : 1.5; border.color: "white"
        Icon { visible: parent.on; anchors.centerIn: parent; name: "check"; size: 17; color: Theme.accentText }
    }

    component Header: Column {
        width: root.width
        Band { width: parent.width }
        Item {
            width: parent.width; height: root.showBand ? 52 : 76
            Row {
                anchors { left: parent.left; leftMargin: 28; bottom: parent.bottom; bottomMargin: 14 }
                spacing: 10
                Txt { id: heading; text: root.title; size: 22; font.weight: Font.DemiBold; width: Math.min(implicitWidth, root.width - controls.width - 100) }
                Txt { text: App.games.count; soft: true; size: 15; anchors.baseline: heading.baseline }
                Txt { visible: text && !root.showBand; text: root.storeNote; size: 13; width: Math.min(implicitWidth, Math.max(0, root.width - heading.width - controls.width - 110)); color: root.store && root.store.problem && !root.store.syncing ? Theme.danger : Theme.muted; anchors.baseline: heading.baseline }
            }
        }
    }

    Image { // sfondo scelto dal tema
        anchors.fill: parent
        visible: Theme.picture
        source: Theme.picture ? "file://" + encodeURI(Theme.picture) : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: Theme.pictureOpacity
    }

    GridView {
        id: gridView
        readonly property int columns: Math.max(1, Math.floor((width - 40) / (root.coverWidth + 20)))
        visible: root.grid
        anchors.fill: parent
        cellWidth: Math.floor((width - 36) / columns)
        cellHeight: Math.round((cellWidth - 20) * 1.5) + Math.round(54 * Theme.fontScale)
        model: root.grid ? App.games : null
        header: Header { onHeightChanged: if (gridView.contentY < 0 || gridView.currentIndex <= 0) Qt.callLater(gridView.positionViewAtBeginning) }
        footer: Item { height: root.choosing ? 100 : 28 }
        clip: true
        cacheBuffer: 600
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: true
        activeFocusOnTab: true
        ScrollBar.vertical: Scroll {}
        Keys.onPressed: event => root.keys(event, gridView)
        delegate: Item {
            id: cell
            required property int index
            required property string gameId
            required property string title
            required property string cover
            required property string gameIcon
            required property int availability
            required property bool favorite
            required property bool running
            required property real playSeconds
            required property bool updatable
            readonly property var task: Stores.tasks[gameId]
            readonly property bool chosen: !!root.picked[gameId]
            readonly property bool focused: GridView.isCurrentItem && gridView.activeFocus
            readonly property bool ready: availability === 0
            width: gridView.cellWidth; height: gridView.cellHeight
            Accessible.role: Accessible.ListItem
            Accessible.name: title

            Cover {
                id: art
                x: 28; width: parent.width - 20; height: Math.round(width * 1.5)
                file: cell.cover; icon: cell.gameIcon; title: cell.title; ready: cell.ready
                Rectangle {
                    anchors.fill: parent; anchors.margins: -4; radius: Theme.radius + 4
                    color: "transparent"; border.width: 2; border.color: Theme.accent; visible: cell.focused
                }
                Rectangle {
                    anchors.fill: parent; radius: Theme.radius; color: "black"
                    opacity: hover.hovered || cell.chosen ? 0.35 : 0
                    Behavior on opacity { NumberAnimation { duration: 90 } }
                }
                Tick { visible: root.choosing; on: cell.chosen; anchors { right: parent.right; top: parent.top; margins: 8 } }
                Btn {
                    visible: !root.choosing && ((hover.hovered && cell.availability !== 1 && !cell.task) || cell.running)
                    primary: true; focusPolicy: Qt.NoFocus
                    iconName: cell.running ? "stop" : cell.ready ? "play" : "download"
                    tip: cell.running ? qsTr("Stop") : cell.ready ? qsTr("Play") : qsTr("Install")
                    width: 44; height: 44
                    anchors { right: parent.right; bottom: parent.bottom; margins: 10 }
                    onClicked: cell.running ? App.stop(cell.gameId) : App.play(cell.gameId)
                }
                Bar {
                    visible: !!cell.task && cell.task.state !== 5
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 10 }
                    height: 6; percent: cell.task ? cell.task.percent : -1; paused: !!cell.task && cell.task.state !== 1
                }
                Rectangle {
                    visible: cell.favorite
                    width: 28; height: 28; radius: 14; color: Qt.rgba(0, 0, 0, 0.6)
                    anchors { left: parent.left; top: parent.top; margins: 8 }
                    Icon { name: "heart-full"; size: 15; color: "white"; anchors.centerIn: parent }
                }
            }
            Column {
                anchors { left: art.left; right: art.right; top: art.bottom; topMargin: 8 }
                Txt { text: cell.title; width: parent.width; font.weight: Font.Medium; color: cell.ready ? Theme.text : Theme.muted }
                Txt {
                    width: parent.width; soft: true; size: 13
                    text: cell.running ? qsTr("Playing now") : cell.task ? cell.task.text : cell.updatable ? qsTr("Update available") : cell.availability === 1 ? qsTr("Disk not connected") : cell.availability === 2 ? qsTr("Not installed") : cell.playSeconds > 0 ? App.duration(cell.playSeconds) : qsTr("Not played yet")
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: tap; acceptedModifiers: Qt.KeyboardModifierMask; onTapped: { gridView.currentIndex = cell.index; root.tapped(cell.gameId, tap.point.modifiers) } }
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: { gridView.currentIndex = cell.index; root.menuFor(cell.gameId) } }
        }
    }

    ListView {
        id: listView
        visible: !root.grid
        anchors.fill: parent
        model: root.grid ? null : App.games
        header: Header { onHeightChanged: if (listView.contentY < 0 || listView.currentIndex <= 0) Qt.callLater(listView.positionViewAtBeginning) }
        footer: Item { height: root.choosing ? 100 : 28 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        activeFocusOnTab: true
        ScrollBar.vertical: Scroll {}
        Keys.onPressed: event => root.keys(event, listView)
        delegate: Item {
            id: line
            required property int index
            required property string gameId
            required property string title
            required property string cover
            required property string gameIcon
            required property int source
            required property int availability
            required property bool favorite
            required property bool running
            required property real playSeconds
            required property real lastPlayed
            required property real sizeBytes
            required property bool updatable
            readonly property var task: Stores.tasks[gameId]
            readonly property bool ready: availability === 0
            readonly property bool roomy: width > 860
            width: listView.width; height: Math.round(58 * Theme.fontScale)
            Accessible.role: Accessible.ListItem
            Accessible.name: title
            Rectangle {
                anchors { fill: parent; leftMargin: 18; rightMargin: 18 }
                radius: Theme.radius
                color: rowHover.hovered ? Theme.surface : "transparent"
                border.width: line.ListView.isCurrentItem && listView.activeFocus ? 2 : 0; border.color: Theme.accent
            }
            Cover {
                id: thumb
                x: 28; width: 30; height: 45; corner: Math.min(3, Theme.radius); anchors.verticalCenter: parent.verticalCenter
                file: line.cover; icon: line.gameIcon; title: line.title; ready: line.ready
                Tick { visible: root.choosing; on: !!root.picked[line.gameId]; anchors.centerIn: parent }
            }
            Txt {
                anchors { left: thumb.right; leftMargin: 14; right: facts.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
                text: line.title; font.weight: Font.Medium; color: line.ready ? Theme.text : Theme.muted
            }
            Row {
                id: facts
                anchors { right: parent.right; rightMargin: 28; verticalCenter: parent.verticalCenter }
                spacing: 16
                Icon { name: "heart-full"; size: 15; color: Theme.muted; opacity: line.favorite ? 1 : 0; anchors.verticalCenter: parent.verticalCenter }
                Txt { visible: line.roomy; width: 130; soft: true; size: 13; text: App.sourceName(line.source); anchors.verticalCenter: parent.verticalCenter }
                Txt { visible: line.roomy; width: 90; soft: true; size: 13; text: App.size(line.sizeBytes); horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter }
                Txt { width: 190; soft: true; size: 13; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter
                        text: line.task ? line.task.text : line.updatable ? qsTr("Update available") : line.availability === 1 ? qsTr("Disk not connected") : line.availability === 2 ? qsTr("Not installed") : App.when(line.lastPlayed) }
                Txt { width: 70; size: 13; horizontalAlignment: Text.AlignRight; text: line.playSeconds > 0 ? App.duration(line.playSeconds) : "–"; anchors.verticalCenter: parent.verticalCenter }
                Btn {
                    flat: true; focusPolicy: Qt.NoFocus; enabled: line.availability !== 1 && !line.task
                    iconName: line.running ? "stop" : line.ready ? "play" : "download"
                    tip: line.running ? qsTr("Stop") : line.ready ? qsTr("Play") : qsTr("Install")
                    onClicked: line.running ? App.stop(line.gameId) : App.play(line.gameId)
                }
            }
            HoverHandler { id: rowHover }
            TapHandler { id: lineTap; acceptedModifiers: Qt.KeyboardModifierMask; onTapped: { listView.currentIndex = line.index; root.tapped(line.gameId, lineTap.point.modifiers) } }
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: { listView.currentIndex = line.index; root.menuFor(line.gameId) } }
        }
    }

    Row { // resta fermo mentre la libreria scorre
        id: controls
        anchors { right: parent.right; rightMargin: 28; top: parent.top; topMargin: 14 }
        spacing: 8
        Slider {
            id: slider
            visible: root.grid && root.width > 800
            from: 120; to: 260; value: App.settings.coverWidth
            width: 110; height: 36
            Accessible.name: qsTr("Cover size")
            onPressedChanged: if (!pressed) App.setSetting("coverWidth", Math.round(value))
            background: Rectangle { x: 8; y: 17; width: slider.width - 16; height: 2; color: Theme.muted; opacity: 0.6 }
            handle: Rectangle { x: 4 + slider.visualPosition * (slider.width - 24); y: 10; width: 16; height: 16; radius: 8; color: Theme.text; border.width: slider.visualFocus ? 2 : 0; border.color: Theme.accent }
        }
        Choice {
            implicitWidth: 170
            enabled: App.games.section !== "recent"
            value: App.games.section === "recent" ? "played" : App.games.order
            options: [{ id: "title", name: qsTr("By name") }, { id: "played", name: qsTr("Last played") }, { id: "time", name: qsTr("Most played") }, { id: "added", name: qsTr("Newest first") }, { id: "size", name: qsTr("Largest first") }, { id: "rating", name: qsTr("Best rated") }]
            onPicked: id => { App.games.order = id; App.setSetting("order", id) }
        }
        Btn {
            id: filterButton
            iconName: "filter"; text: filters.active ? filters.active : ""; tip: qsTr("Filter")
            onClicked: filters.visible ? filters.close() : filters.start()
            FilterPopup { id: filters; x: parent.width - width; y: parent.height + 6 }
        }
        Btn { iconName: "select"; tip: qsTr("Select several games"); onClicked: root.choosing ? root.stopChoosing() : root.choosing = true }
        Btn { iconName: root.grid ? "list" : "grid"; tip: root.grid ? qsTr("Show as a list") : qsTr("Show as covers"); onClicked: App.setSetting("view", root.grid ? "list" : "grid") }
    }

    SelectionBar {
        visible: root.choosing
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 20 }
        ids: root.pickedIds
        onAll: root.pickAll()
        onDone: root.stopChoosing()
    }

    Column {
        visible: App.games.count === 0 && !App.scanning
        anchors.centerIn: parent
        spacing: 14
        width: 380
        Txt {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; size: 20; font.weight: Font.DemiBold
            text: App.games.search ? qsTr("No game matches “%1”").arg(App.games.search) : root.filtered ? qsTr("No game matches these filters") : qsTr("Nothing here yet")
        }
        Txt {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; soft: true
            visible: !root.filtered || !!App.games.search
            text: App.games.search ? qsTr("Check the spelling, or search from “All games”.")
                : App.games.section === "favorites" ? qsTr("Right-click a game and choose “Add to favorites”.")
                : App.games.section.startsWith("collection:") ? qsTr("Right-click a game to put it in this collection.")
                : App.games.section === "recent" ? qsTr("The games you play will appear here.")
                : root.store ? (root.storeNote || qsTr("The games you own there will appear here."))
                : qsTr("Drop a game here, or add it by choosing its file.")
        }
        Btn { visible: root.filtered; text: qsTr("Clear the filters"); primary: true; anchors.horizontalCenter: parent.horizontalCenter; onClicked: App.games.facets = ({}) }
        Btn { visible: !App.games.search && !root.filtered && (App.games.section === "all" || App.games.section === "source:2"); text: qsTr("Add a game"); primary: true; iconName: "plus"; anchors.horizontalCenter: parent.horizontalCenter; onClicked: root.addGame() }
    }
}
