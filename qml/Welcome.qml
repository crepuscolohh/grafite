import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Configurazione guidata: lingua e tema, poi i giochi trovati.
Rectangle {
    id: root
    property var found: null
    property var skipped: ({})
    property bool steam: true
    property bool onlineArt: false
    property int step: 0
    color: Theme.background

    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: event => event.accepted = true }
    Connections { target: App; function onDetected(result) { root.found = result } }

    Flickable {
        anchors { fill: parent; bottomMargin: 88 }
        contentHeight: pane.height + 100
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Scroll {}
        Column {
            id: pane
            width: Math.min(root.width - 80, 720)
            x: (root.width - width) / 2; y: Math.max(48, (root.height - 88 - height) / 3)
            spacing: 28

            Column {
                visible: root.step === 0
                width: parent.width; spacing: 28
                Image { source: "qrc:/packaging/io.github.grafite.svg"; sourceSize: Qt.size(72, 72) }
                Txt { text: qsTr("All your games in one place"); size: 34; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap }
                Txt { text: qsTr("Choose a language and a look. You can change both later in the settings."); soft: true; size: 16; width: parent.width; wrapMode: Text.Wrap }
                Choice { value: App.settings.language; options: App.languages.map(l => ({ id: l.code, name: l.name })); onPicked: id => App.setSetting("language", id) }
                Flow { width: parent.width; spacing: 16; Repeater { model: Theme.themes; ThemeCard {} } }
            }

            Column {
                visible: root.step === 1
                width: parent.width; spacing: 24
                Txt { text: root.found ? qsTr("These are the games on this computer") : qsTr("Looking for games…"); size: 28; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap }
                Toggle {
                    width: parent.width; visible: !!root.found
                    enabled: !!root.found && root.found.steam.length > 0
                    text: "Steam"
                    on: root.steam && enabled
                    onSwitched: on => root.steam = on
                    hint: !root.found ? "" : !root.found.steam.length ? qsTr("Steam is not installed on this computer.")
                        : qsTr("%n installed", "", root.found.ready)
                          + (root.found.unplugged ? ", " + qsTr("%n on disks not connected", "", root.found.unplugged) : "")
                          + (root.found.before ? ", " + qsTr("%n played before", "", root.found.before) : "")
                }
                Setting {
                    visible: !!root.found
                    label: qsTr("Games in the applications menu")
                    hint: root.found && root.found.menu.length ? qsTr("Leave out what is not a game.") : qsTr("None found.")
                    Flow {
                        width: parent.width; spacing: 8
                        Repeater {
                            model: root.found ? root.found.menu : []
                            Btn {
                                required property var modelData
                                readonly property bool kept: !root.skipped[modelData.id]
                                text: modelData.title; iconName: kept ? "check" : "plus"; flat: !kept
                                Accessible.role: Accessible.CheckBox
                                Accessible.checked: kept
                                onClicked: { const s = Object.assign({}, root.skipped); s[modelData.id] = kept; root.skipped = s }
                            }
                        }
                    }
                }
                Toggle { visible: !!root.found; width: parent.width; text: qsTr("Download missing covers"); hint: (root.found && root.found.noCover ? qsTr("%n game(s) have no cover on this computer.", "", root.found.noCover) + " " : "") + qsTr("Sends the names of games without a cover to the public Steam catalogue."); on: root.onlineArt; onSwitched: on => root.onlineArt = on }
                Txt { visible: !!root.found; width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Epic Games, GOG and Amazon Games can be connected from the sidebar. Games downloaded elsewhere can be added by dropping them in the window.") }
            }
        }
    }
    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 88; color: Theme.sidebar
        Row {
            anchors { right: parent.right; rightMargin: 40; verticalCenter: parent.verticalCenter }
            spacing: 10
            Btn { visible: root.step > 0; text: qsTr("Back"); flat: true; height: 44; onClicked: root.step = 0 }
            Btn {
                primary: true; height: 44
                enabled: root.step === 0 || !!root.found
                text: root.step === 0 ? qsTr("Continue") : qsTr("Open the library")
                onClicked: root.step === 0 ? root.step = 1 : App.finishWelcome(root.steam && root.found.steam.length > 0, root.found.menu.map(m => m.id).filter(id => !root.skipped[id]), root.onlineArt)
            }
        }
    }
}
