import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Condizioni che si sommano: un gioco si vede solo se le rispetta tutte.
Popup {
    id: root
    readonly property var facets: App.games.facets
    readonly property int active: Object.keys(facets).length
    readonly property var statuses: [{ id: 0, name: qsTr("No status") }, { id: 1, name: qsTr("To play") }, { id: 2, name: qsTr("Playing") }, { id: 3, name: qsTr("Finished") }, { id: 4, name: qsTr("Given up") }]
    function start() { open() }
    function pick(key, value) {
        const next = {}
        for (const k in facets) if (k !== key) next[k] = facets[k]
        if (value !== null) next[key] = value
        App.games.facets = next
    }
    padding: 18
    background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }

    component Facet: Column {
        id: facet
        property string name
        property string key
        property var options: []
        spacing: 5
        Txt { text: facet.name; soft: true; size: 13 }
        Choice {
            width: 200
            value: root.facets[facet.key] === undefined ? null : root.facets[facet.key]
            options: [{ id: null, name: qsTr("Any") }].concat(facet.options)
            onPicked: id => root.pick(facet.key, id)
        }
    }
    contentItem: Column {
        spacing: 16
        Grid {
            columns: 2; columnSpacing: 16; rowSpacing: 14
            Facet { name: qsTr("Status"); key: "status"; options: root.statuses }
            Facet { name: qsTr("Rating"); key: "rating"; options: [5, 4, 3, 2, 1].map(n => ({ id: n, name: n === 5 ? qsTr("5 stars") : qsTr("%n star(s) or more", "", n) })) }
            Facet { name: qsTr("Genre"); key: "genre"; options: Discover.genres; visible: Discover.genres.length > 0 }
            Facet { name: qsTr("Comes from"); key: "source"; options: [0, 3, 4, 5, 1, 2].filter(s => App.counts["source:" + s] > 0).map(s => ({ id: s, name: App.sourceName(s) })) }
            Facet { name: qsTr("Made for"); key: "kind"; options: [{ id: 0, name: "Linux" }, { id: 1, name: "Windows" }, { id: 2, name: "Steam" }, { id: 3, name: qsTr("An emulator") }] }
            Facet { name: qsTr("Installed"); key: "installed"; options: [{ id: true, name: qsTr("Yes") }, { id: false, name: qsTr("No") }] }
            Facet { name: qsTr("Already played"); key: "unplayed"; options: [{ id: false, name: qsTr("Yes") }, { id: true, name: qsTr("No") }] }
        }
        Txt { visible: !Discover.genres.length; width: 416; wrapMode: Text.Wrap; soft: true; size: 13; text: qsTr("To filter by genre, download the information about your games from the settings.") }
        Row {
            anchors.right: parent.right; spacing: 8
            Btn { text: qsTr("Clear"); flat: true; enabled: root.active > 0; onClicked: App.games.facets = ({}) }
            Btn { text: qsTr("Done"); onClicked: root.close() }
        }
    }
}
