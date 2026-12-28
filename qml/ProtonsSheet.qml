import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Le versioni di GE-Proton: quelle scaricate e quelle da scaricare. L'elenco in rete si chiede con un pulsante.
Sheet {
    id: root
    readonly property bool busy: !!Toolbox.job.name
    function start() { Toolbox.refreshProtons(); open() }
    title: qsTr("Proton versions")
    width: Math.min(parent.width - 48, 620)
    Column {
        width: parent.width; spacing: 16
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Proton runs Windows games. GE-Proton is a version made by the community: it often helps when a game does not start, or its videos do not play.") }
        Column {
            visible: Toolbox.protons.length > 0
            width: parent.width; spacing: 8
            Txt { text: qsTr("On this computer"); font.weight: Font.DemiBold }
            Repeater {
                model: Toolbox.protons
                Item {
                    id: mine
                    required property var modelData
                    width: parent.width; height: 40
                    Txt { anchors { left: parent.left; right: drop.left; rightMargin: 12; verticalCenter: parent.verticalCenter } text: mine.modelData.name + ", " + mine.modelData.size + (mine.modelData.used ? ", " + qsTr("chosen by %n game(s)", "", mine.modelData.used) : "") }
                    Btn { id: drop; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: qsTr("Delete"); flat: true; danger: true; onClicked: Toolbox.removeProton(mine.modelData.name) }
                }
            }
        }
        Column {
            visible: root.busy
            width: parent.width; spacing: 8
            Txt { width: parent.width; text: root.busy ? Toolbox.job.name + ", " + Toolbox.job.text : "" }
            Bar { width: parent.width; percent: root.busy ? Toolbox.job.percent : -1 }
        }
        Column {
            visible: Toolbox.releases.length > 0
            width: parent.width; spacing: 8
            Txt { text: qsTr("To download"); font.weight: Font.DemiBold }
            ListView {
                width: parent.width; height: Math.min(contentHeight, 190)
                clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: Scroll {}
                model: Toolbox.releases
                delegate: Item {
                    id: release
                    required property var modelData
                    width: ListView.view.width - 10; height: 40
                    Txt { anchors { left: parent.left; right: get.left; rightMargin: 12; verticalCenter: parent.verticalCenter } text: [release.modelData.name, release.modelData.size, release.modelData.when].join(", ") }
                    Btn { id: get; anchors { right: parent.right; verticalCenter: parent.verticalCenter } enabled: !release.modelData.have && !root.busy; text: release.modelData.have ? qsTr("Here already") : qsTr("Download"); onClicked: Toolbox.download(release.modelData.name) }
                }
            }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: qsTr("From the GitHub page of its author, GloriousEggroll. Grafite checks that each file is the published one before unpacking it.") }
        }
        Txt { visible: !!Toolbox.releasesError; width: parent.width; wrapMode: Text.Wrap; color: Theme.danger; text: qsTr("The list could not be read: %1").arg(Toolbox.releasesError) }
    }
    buttons: [
        Btn { visible: root.busy && Toolbox.job.percent >= 0; text: qsTr("Stop the download"); flat: true; onClicked: Toolbox.cancelDownload() },
        Btn { visible: !Toolbox.releases.length; text: Toolbox.reading ? qsTr("Reading the list…") : qsTr("See the latest versions"); enabled: !Toolbox.reading; onClicked: Toolbox.loadReleases() },
        Btn { text: qsTr("Close"); primary: true; onClicked: root.close() }
    ]
}
