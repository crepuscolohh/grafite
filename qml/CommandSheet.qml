import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Grafite 1.0

// Ctrl+K: scrivere due lettere e premere Invio. Giochi e azioni, senza staccare le mani dalla tastiera.
Popup {
    id: root
    property var actions: [] // {name, icon, run}
    property var hits: []
    function start() { query.text = ""; look(); open(); query.forceActiveFocus() }
    function look() {
        const games = Extras.find(query.text).map(g => ({ kind: "game", id: g.id, name: g.title, cover: g.cover, icon: g.icon, ready: g.ready }))
        const found = actions.filter(a => a.visible !== false && Extras.wordsMatch(a.name, query.text))
        // Senza testo prima i giochi recenti; con un testo, un'azione che comincia così passa davanti.
        const first = query.text.trim() ? found.filter(a => a.name.toLowerCase().startsWith(query.text.trim().toLowerCase())) : []
        hits = first.concat(games, found.filter(a => first.indexOf(a) < 0)).slice(0, 12)
        list.currentIndex = 0
    }
    function go(open) {
        const hit = hits[list.currentIndex]
        if (!hit) return
        close()
        if (hit.kind !== "game") hit.run()
        else if (open || !hit.ready) root.openGame(hit.id)
        else App.play(hit.id)
    }
    signal openGame(string id)

    parent: T.Overlay.overlay
    x: Math.round((parent.width - width) / 2); y: Math.round(parent.height * 0.14)
    width: Math.min(parent.width - 48, 600)
    padding: 8; modal: true; focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Math.min(Theme.radius * 1.5, 24) }
    T.Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    contentItem: Column {
        spacing: 8
        Field {
            id: query
            width: parent.width; height: Math.round(46 * Theme.fontScale); iconName: "search"
            placeholderText: qsTr("A game, or something to do")
            Accessible.name: placeholderText
            onTextEdited: root.look()
            Keys.onDownPressed: list.incrementCurrentIndex()
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onReturnPressed: event => root.go(event.modifiers & Qt.ControlModifier)
            Keys.onEnterPressed: event => root.go(event.modifiers & Qt.ControlModifier)
        }
        ListView {
            id: list
            width: parent.width; height: contentHeight
            interactive: false; keyNavigationWraps: true
            model: root.hits.length
            delegate: AbstractButton {
                id: row
                required property int index
                readonly property var hit: root.hits[index] || ({ name: "" })
                readonly property bool game: hit.kind === "game"
                width: list.width; height: Math.round(40 * Theme.fontScale)
                focusPolicy: Qt.NoFocus
                Accessible.name: hit.name
                background: Rectangle { radius: Theme.radius; color: list.currentIndex === row.index ? Theme.raised : "transparent" }
                contentItem: Item {
                    Cover { visible: row.game; x: 10; width: 20; height: 30; corner: 2; anchors.verticalCenter: parent.verticalCenter; file: row.hit.cover || ""; icon: row.game ? row.hit.icon || "" : ""; title: row.hit.name }
                    Icon { visible: !row.game; x: 11; name: row.game ? "" : row.hit.icon || ""; anchors.verticalCenter: parent.verticalCenter; color: Theme.muted }
                    Txt { x: 42; width: parent.width - 60 - does.width; anchors.verticalCenter: parent.verticalCenter; text: row.hit.name; font.weight: row.game ? Font.Medium : Font.Normal }
                    Txt { id: does; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } soft: true; size: 13; text: !row.game ? "" : row.hit.ready ? qsTr("Play") : qsTr("Open its page"); width: implicitWidth }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor; onHoveredChanged: if (hovered) list.currentIndex = row.index }
                onClicked: { list.currentIndex = index; root.go(false) }
            }
        }
        Txt { visible: !root.hits.length; text: qsTr("Nothing matches."); soft: true; leftPadding: 12; bottomPadding: 8 }
        Txt { visible: root.hits.some(h => h.kind === "game"); text: qsTr("Enter to play, Ctrl+Enter to open the page"); soft: true; size: 12; leftPadding: 12; bottomPadding: 6 }
    }
}
