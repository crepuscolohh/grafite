import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Tutto ciò che conviene sapere prima di scaricare: spazio, cartella, lingua, extra, licenze.
Sheet {
    id: root
    property var game: ({})
    property var plan: null
    property string folder
    property bool linux: false
    property string language
    property bool dlcs: true
    property bool agreed: false
    property real free: 0
    readonly property var platforms: game.platforms || []
    readonly property real need: plan ? plan.disk + (dlcs ? plan.dlcDisk : 0) : 0
    readonly property real download: plan ? plan.download + (dlcs ? plan.dlcDownload : 0) : 0
    readonly property bool fits: need < free
    readonly property bool ready: !!plan && !plan.error && fits && (!plan.licences.length || agreed)

    function start(id) {
        App.currentId = id; game = App.current
        linux = platforms.indexOf("linux") >= 0; language = App.settings.language
        dlcs = true; agreed = false; folder = Stores.gamesDir(); free = Stores.freeSpace(folder)
        open()
        if (!game.blocked) ask()
    }
    function ask() { plan = null; Stores.plan(game.id, linux, language) }
    function use(path) { if (path) { folder = path; free = Stores.freeSpace(path) } }
    function install() {
        Stores.install(game.id, { folder: folder, native: linux, language: plan.language, dlcs: dlcs, version: plan.version, bytes: need, licencesAccepted: agreed && plan.licences.length > 0 })
        close()
    }

    title: qsTr("Install %1").arg(game.title || "")
    width: Math.min(parent.width - 48, 580)
    Connections {
        target: Stores
        enabled: root.opened
        // Una risposta vecchia può arrivare dopo aver cambiato lingua o sistema.
        function onPlanned(id, plan) { if (id === root.game.id && plan.native === root.linux && plan.asked === root.language) root.plan = plan }
    }

    Txt {
        visible: !!root.game.blocked
        width: parent.width; wrapMode: Text.Wrap
        text: qsTr("This game is installed and started by another program, %1. Grafite cannot install it for you. You can run that program's Windows installer from “Add a game”.").arg(root.game.blocked || "")
    }
    Column {
        visible: !root.game.blocked
        width: parent.width; spacing: 18
        Setting {
            label: qsTr("Folder")
            Row {
                width: parent.width; spacing: 8
                Field { width: parent.width - pick.width - 8; value: root.folder; onEdited: text => root.use(text) }
                Btn { id: pick; text: qsTr("Choose…"); onClicked: root.use(App.chooseDir(qsTr("Folder for your games"), root.folder)) }
            }
        }
        Setting {
            visible: root.platforms.length > 1
            label: qsTr("Version")
            Choice {
                value: root.linux ? "linux" : "windows"
                options: [{ id: "linux", name: "Linux" }, { id: "windows", name: "Windows" }]
                onPicked: id => { root.linux = id === "linux"; root.ask() }
            }
        }
        Setting {
            visible: !!root.plan && root.plan.languages.length > 1
            label: qsTr("Language")
            Choice { value: root.plan ? root.plan.language : ""; options: root.plan ? root.plan.languages : []; onPicked: id => { root.language = id; root.ask() } }
        }
        Toggle {
            visible: !!root.plan && root.plan.dlcs.length > 0
            width: parent.width; text: qsTr("Also install the extra content you own")
            hint: root.plan ? root.plan.dlcs.slice(0, 6).join(", ") + (root.plan.dlcs.length > 6 ? "…" : "") : ""
            on: root.dlcs; onSwitched: on => root.dlcs = on
        }
        Column {
            visible: !!root.plan && root.plan.licences.length > 0
            width: parent.width; spacing: 8
            Txt { width: parent.width; wrapMode: Text.Wrap; text: qsTr("The store asks you to accept these terms:") }
            Repeater {
                model: root.plan ? root.plan.licences : []
                Btn { required property var modelData; text: modelData.title; iconName: "window"; onClicked: Qt.openUrlExternally(modelData.url) }
            }
            Toggle { width: parent.width; text: qsTr("I have read them and I accept"); on: root.agreed; onSwitched: on => root.agreed = on }
        }
        Txt {
            width: parent.width; wrapMode: Text.Wrap
            color: root.plan && (root.plan.error || !root.fits) ? Theme.danger : Theme.muted
            text: !root.plan ? qsTr("Asking the store for the details…")
                : root.plan.error ? root.plan.error
                : !root.fits ? qsTr("There is not enough space here: the game needs %1 and %2 are free.").arg(App.size(root.need)).arg(App.size(root.free))
                : qsTr("Downloads %1 and takes %2 on the disk. %3 are free.").arg(App.size(root.download)).arg(App.size(root.need)).arg(App.size(root.free))
        }
    }

    buttons: [
        Btn { text: root.game.blocked ? qsTr("Close") : qsTr("Cancel"); flat: true; onClicked: root.close() },
        Btn { visible: !!root.plan && !!root.plan.error; text: qsTr("Try again"); onClicked: root.ask() },
        Btn { visible: !root.game.blocked; primary: true; iconName: "download"; text: qsTr("Install"); enabled: root.ready; onClicked: root.install() }
    ]
}
