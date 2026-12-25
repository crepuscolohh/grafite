import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Flickable {
    id: root
    signal open(string id)
    signal cancelRequested(var job)
    signal logRequested(string id)
    signal connectRequested()
    signal proRequested()
    readonly property bool connected: Stores.list.some(s => s.signedIn)
    readonly property bool syncing: Stores.list.some(s => s.syncing)
    contentHeight: column.height + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}

    component Line: Item {
        id: line
        property var game
        default property alias content: middle.data
        property alias actions: actionRow.data
        width: parent.width; height: Math.max(76, middle.height + 20)
        Cover {
            id: thumb
            width: 48; height: 72; corner: Math.min(4, Theme.radius); anchors.verticalCenter: parent.verticalCenter
            file: line.game.cover || ""; icon: line.game.icon || ""; title: line.game.title
            TapHandler { onTapped: root.open(line.game.id) }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        Column {
            id: middle
            anchors { left: thumb.right; leftMargin: 16; right: actionRow.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            spacing: 6
            Txt { width: parent.width; text: line.game.title; size: 15; font.weight: Font.Medium }
        }
        Row { id: actionRow; spacing: 8; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
    }

    Column {
        id: column
        x: 28; y: 28
        width: Math.min(root.width - 56, 860)
        spacing: 28
        Txt { text: qsTr("Downloads"); size: 26; font.weight: Font.DemiBold }

        Txt {
            visible: !Stores.downloads.length
            width: parent.width; wrapMode: Text.Wrap; soft: true
            text: root.connected ? qsTr("Nothing is being downloaded. Choose a game from one of your stores to install it.")
                                 : qsTr("Connect Epic Games, GOG or Amazon Games to install the games you own there.")
        }
        Btn { visible: !root.connected; primary: true; text: qsTr("Connect a store"); onClicked: root.connectRequested() }

        ProPart { part: "WaitingPart"; host: root }
        Column {
            visible: Stores.downloads.length > 0
            width: parent.width; spacing: 14
            Repeater {
                model: Stores.downloads
                Line {
                    id: job
                    required property var modelData
                    readonly property var task: Stores.tasks[modelData.id] || ({ percent: -1, text: "", detail: "" })
                    game: modelData
                    Bar { width: parent.width; percent: job.task.percent; paused: job.modelData.state !== 1 }
                    Txt { width: parent.width; soft: true; size: 13; text: [job.task.text, job.task.detail].filter(t => t).join(", ") }
                    Txt { visible: !!job.modelData.error; width: parent.width; wrapMode: Text.Wrap; size: 13; color: Theme.danger; text: job.modelData.error }
                    actions: [
                        Btn { visible: job.modelData.state === 4; text: qsTr("Log"); flat: true; onClicked: root.logRequested(Stores.logId(job.modelData.id)) },
                        Btn { visible: job.modelData.state === 0 || job.modelData.state === 1; iconName: "pause"; tip: qsTr("Pause"); onClicked: Stores.pause(job.modelData.id) },
                        Btn { visible: job.modelData.state >= 3; text: job.modelData.state === 4 ? qsTr("Try again") : qsTr("Resume"); iconName: job.modelData.state === 4 ? "refresh" : "download"; onClicked: Stores.resume(job.modelData.id) },
                        Btn { iconName: "close"; tip: qsTr("Cancel"); flat: true; enabled: job.modelData.state !== 2; onClicked: root.cancelRequested(job.modelData) }
                    ]
                }
            }
        }

        ProPart { part: "SchedulePart"; host: root; wanted: root.connected; width: Math.min(parent.width, 640) }
        Column {
            visible: root.connected
            width: parent.width; spacing: 14
            Txt { text: qsTr("Updates"); size: 18; font.weight: Font.DemiBold }
            Txt {
                visible: !Stores.updates.length
                width: parent.width; wrapMode: Text.Wrap; soft: true
                text: root.syncing ? qsTr("Asking your stores…") : qsTr("The games you installed from your stores are up to date.")
            }
            Repeater {
                model: Stores.updates
                Line {
                    id: update
                    required property var modelData
                    game: modelData
                    Txt { width: parent.width; soft: true; size: 13; text: App.sourceName(update.modelData.source) }
                    actions: [ Btn { text: qsTr("Update"); iconName: "download"; onClicked: Stores.update(update.modelData.id) } ]
                }
            }
            Flow {
                width: parent.width; spacing: 8
                Btn { visible: Stores.updates.length > 1; primary: true; text: qsTr("Update all"); onClicked: Stores.updateAll() }
                Btn { text: root.syncing ? qsTr("Checking…") : qsTr("Check now"); iconName: "refresh"; enabled: !root.syncing; onClicked: Stores.syncAll() }
            }
        }
    }
}
