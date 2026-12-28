import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Dove è finito lo spazio: dischi, giochi più grandi, cartelle di Windows rimaste da giochi tolti, versioni di Proton.
Flickable {
    id: root
    signal open(string id)
    signal menuFor(string id)
    signal protonsRequested()
    readonly property var data: Toolbox.storage
    contentHeight: column.height + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}
    onVisibleChanged: if (visible) Toolbox.measure()

    component Part: Column {
        property string title
        property string about
        width: parent.width; spacing: 14
        Column {
            width: parent.width; spacing: 4
            Txt { text: title; size: 18; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap }
            Txt { visible: text; text: about; soft: true; width: parent.width; wrapMode: Text.Wrap }
        }
    }

    Column {
        id: column
        x: 28; y: 28
        width: Math.min(root.width - 56, 760)
        spacing: 36
        Item {
            width: parent.width; height: 40
            Txt { text: qsTr("Disk space"); size: 26; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
            Btn { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: Toolbox.measuring ? qsTr("Measuring…") : qsTr("Measure again"); iconName: "refresh"; enabled: !Toolbox.measuring; onClicked: Toolbox.measure() }
        }
        Column {
            width: parent.width; spacing: 18
            Repeater {
                model: root.data.disks || []
                Column {
                    id: disk
                    required property var modelData
                    width: column.width; spacing: 7
                    Item {
                        width: parent.width; height: diskName.height
                        Txt { id: diskName; text: disk.modelData.name; font.weight: Font.Medium; width: Math.min(implicitWidth, parent.width - diskFree.width - 16) }
                        Txt { id: diskFree; anchors.right: parent.right; soft: true; text: qsTr("%1 free of %2").arg(disk.modelData.free).arg(disk.modelData.total) }
                    }
                    Bar { width: parent.width; height: 8; percent: disk.modelData.percent }
                }
            }
        }
        Part {
            visible: (root.data.games || []).length > 0
            title: qsTr("The largest games"); about: qsTr("The installed games of known size take %1 in all.").arg(root.data.sum || "")
            Column {
                width: parent.width; spacing: 4
                Repeater {
                    model: root.data.games || []
                    AbstractButton {
                        id: line
                        required property var modelData
                        width: column.width; height: Math.round(58 * Theme.fontScale); hoverEnabled: true
                        Accessible.name: modelData.title + ", " + modelData.size
                        onClicked: root.open(modelData.id)
                        background: Rectangle { radius: Theme.radius; color: line.hovered ? Theme.surface : "transparent"; border.width: line.visualFocus ? 2 : 0; border.color: Theme.accent }
                        contentItem: Item {
                            Cover { id: thumb; x: 8; width: 30; height: 45; corner: Math.min(3, Theme.radius); anchors.verticalCenter: parent.verticalCenter; file: line.modelData.cover; icon: line.modelData.icon; title: line.modelData.title }
                            Column {
                                anchors { left: thumb.right; leftMargin: 14; right: sizeText.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
                                spacing: 5
                                Item {
                                    width: parent.width; height: gameName.height
                                    Txt { id: gameName; text: line.modelData.title; font.weight: Font.Medium; width: Math.min(implicitWidth, parent.width - lastText.width - 14) }
                                    Txt { id: lastText; anchors { right: parent.right; baseline: gameName.baseline } text: line.modelData.last; soft: true; size: 13 }
                                }
                                Bar { width: parent.width; percent: line.modelData.percent }
                            }
                            Txt { id: sizeText; anchors { right: more.left; rightMargin: 6; verticalCenter: parent.verticalCenter } width: 84; horizontalAlignment: Text.AlignRight; text: line.modelData.size }
                            Btn { id: more; anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } flat: true; iconName: "more"; tip: qsTr("More actions"); onClicked: root.menuFor(line.modelData.id) }
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                }
            }
        }
        Part {
            visible: (root.data.leftovers || []).length > 0
            title: qsTr("Windows files with no game"); about: qsTr("They belonged to games that are no longer in the library, and take %1. They may contain saved games, so look before you throw them away.").arg(root.data.wasted || "")
            Column {
                width: parent.width; spacing: 10
                Repeater {
                    model: root.data.leftovers || []
                    Item {
                        id: left
                        required property var modelData
                        width: column.width; height: Math.max(leftText.height, 40)
                        Column {
                            id: leftText
                            anchors { left: parent.left; right: leftButtons.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
                            Txt { width: parent.width; elide: Text.ElideMiddle; text: left.modelData.name; font.weight: Font.Medium }
                            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: qsTr("%1, last changed %2").arg(left.modelData.size).arg(left.modelData.when) }
                        }
                        Row {
                            id: leftButtons
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            spacing: 8
                            Btn { iconName: "folder"; tip: qsTr("Open the folder"); onClicked: App.openPath(left.modelData.path) }
                            Btn { text: qsTr("Move to the trash"); onClicked: { binSheet.item = left.modelData; binSheet.open() } }
                        }
                    }
                }
            }
        }
        Part {
            title: qsTr("Proton versions"); about: Toolbox.protons.length ? qsTr("Downloaded by Grafite: %1").arg(Toolbox.protons.map(p => p.name + " (" + p.size + ")").join(", ")) : qsTr("None downloaded by Grafite.")
            Btn { text: qsTr("Manage…"); onClicked: root.protonsRequested() }
        }
    }
    Sheet {
        id: binSheet
        property var item: ({})
        title: qsTr("Move these Windows files to the trash?")
        Column {
            width: parent.width; spacing: 10
            Txt { width: parent.width; wrapMode: Text.WrapAnywhere; text: binSheet.item.path || "" }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("No game in the library uses them. The space comes back when you empty the trash.") }
        }
        buttons: [
            Btn { text: qsTr("Cancel"); flat: true; onClicked: binSheet.close() },
            Btn { text: qsTr("Move to the trash"); primary: true; onClicked: { binSheet.close(); Toolbox.trashLeftover(binSheet.item.path) } }
        ]
    }
}
