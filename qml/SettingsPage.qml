import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Flickable {
    id: root
    signal deleteTheme()
    signal connectStore(int source)
    signal disconnectStore(var store)
    signal openPro()
    signal importRequested()
    signal protonsRequested()
    contentHeight: column.height + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}

    component Group: Column {
        property string title
        width: parent.width; spacing: 16
        Txt { text: parent.title; size: 18; font.weight: Font.DemiBold; bottomPadding: 2 }
    }
    component ToolLine: Row {
        property string name
        property bool present
        property string about
        spacing: 10
        Icon { name: parent.present ? "check" : "close"; size: 16; color: parent.present ? Theme.text : Theme.muted; anchors.verticalCenter: parent.verticalCenter }
        Txt { text: parent.name; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
        Txt { text: parent.present ? parent.about : qsTr("Not installed. %1").arg(parent.about); soft: true; size: 13; anchors.verticalCenter: parent.verticalCenter }
    }

    Column {
        id: column
        x: 28; y: 28
        width: Math.min(root.width - 56, 760)
        spacing: 40
        Txt { text: qsTr("Settings"); size: 26; font.weight: Font.DemiBold }

        Group {
            title: "Grafite Pro"
            Txt {
                width: parent.width; wrapMode: Text.Wrap; soft: true
                text: !Pro.included ? qsTr("Extras for people who play often. They are not part of this copy, which was built from the public source code.")
                    : Pro.active ? qsTr("Active on this computer. Its extras are set on its page.") : qsTr("Fourteen extras for people who play often: save backups, controller mode, phone remote, statistics and more.")
            }
            Btn { text: Pro.active ? qsTr("Manage Pro") : qsTr("See Grafite Pro"); onClicked: root.openPro() }
        }

        Group {
            title: qsTr("Theme")
            Flow {
                width: parent.width; spacing: 16
                Repeater { model: Theme.themes; ThemeCard {} }
            }
            Flow {
                width: parent.width; spacing: 8
                Btn { text: Theme.builtin ? qsTr("Make your own from this one") : qsTr("Edit this theme"); onClicked: Theme.edit() }
                Btn { text: qsTr("Import…"); onClicked: Theme.importTheme() }
                Btn { text: qsTr("Export…"); onClicked: Theme.exportTheme(Theme.currentId) }
                Btn { visible: !Theme.builtin; text: qsTr("Delete this theme"); flat: true; danger: true; onClicked: root.deleteTheme() }
            }
            Setting {
                label: qsTr("At night"); hint: qsTr("Another theme for the evening. While it is on, choosing a theme above changes this one.")
                Flow {
                    width: parent.width; spacing: 10
                    component Hour: Choice { width: 104; options: Array.from({ length: 48 }, (_, i) => { const t = String(Math.floor(i / 2)).padStart(2, "0") + (i % 2 ? ":30" : ":00"); return { id: t, name: t } }) }
                    component Word: Txt { height: Math.round(36 * Theme.fontScale) }
                    Choice { width: 220; value: App.settings.nightTheme; options: [{ id: "", name: qsTr("Same as by day") }].concat(Theme.themes); onPicked: id => App.setSetting("nightTheme", id) }
                    Word { visible: !!App.settings.nightTheme; text: qsTr("From") }
                    Hour { visible: !!App.settings.nightTheme; value: App.settings.nightFrom; onPicked: id => App.setSetting("nightFrom", id) }
                    Word { visible: !!App.settings.nightTheme; text: qsTr("to") }
                    Hour { visible: !!App.settings.nightTheme; value: App.settings.nightTo; onPicked: id => App.setSetting("nightTo", id) }
                }
            }
        }

        Group {
            title: qsTr("General")
            Setting { label: qsTr("Language"); Choice { value: App.settings.language; options: App.languages.map(l => ({ id: l.code, name: l.name })); onPicked: id => App.setSetting("language", id) } }
            Toggle { width: parent.width; text: qsTr("Minimize when a game starts"); on: App.settings.minimize; onSwitched: on => App.setSetting("minimize", on) }
            Toggle { width: parent.width; enabled: Tray.available; text: qsTr("Stay in the system tray"); hint: Tray.available ? qsTr("Closing the window leaves an icon with your recent games, and downloads go on.") : qsTr("Your desktop does not show tray icons."); on: App.settings.tray && Tray.available; onSwitched: on => App.setSetting("tray", on) }
            Toggle { width: parent.width; text: qsTr("Show a game you own in several stores only once"); hint: qsTr("The installed copy comes first. The page of a store still shows all of its games."); on: App.settings.mergeTwins; onSwitched: on => App.setSetting("mergeTwins", on) }
            Setting {
                label: qsTr("Remind me to take a break"); hint: qsTr("With a notification, while you play.")
                Choice { width: 260; value: App.settings.breakEvery; options: [{ id: 0, name: qsTr("Never") }, { id: 30, name: qsTr("Every 30 minutes") }, { id: 60, name: qsTr("Every hour") }, { id: 90, name: qsTr("Every hour and a half") }, { id: 120, name: qsTr("Every two hours") }]; onPicked: id => App.setSetting("breakEvery", id) }
            }
            Toggle { width: parent.width; text: qsTr("Download missing covers"); hint: qsTr("Sends the names of games without a cover to the public Steam catalogue."); on: App.settings.onlineArt; onSwitched: on => App.setSetting("onlineArt", on) }
            Toggle { width: parent.width; text: qsTr("Download information and news"); hint: qsTr("When you open a game, sends its name to the public Steam catalogue and its Steam number to ProtonDB."); on: App.settings.onlineInfo; onSwitched: on => App.setSetting("onlineInfo", on) }
            Column {
                visible: Discover.unknown > 0 || Discover.lookingLeft > 0
                width: parent.width; spacing: 8
                Btn { text: Discover.lookingLeft ? qsTr("Stop") : qsTr("Download it now for all your games"); onClicked: Discover.lookingLeft ? Discover.stopLooking() : Discover.lookForAll() }
                Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: Discover.lookingLeft ? qsTr("%n game(s) to go. Slowly, because the catalogue accepts few requests at a time.", "", Discover.lookingLeft) : qsTr("It is missing for %n game(s). With it you can filter the library by genre.", "", Discover.unknown) }
            }
        }

        Group {
            title: qsTr("Where to look for games")
            Toggle { width: parent.width; text: "Steam"; hint: App.steamLabels.length ? qsTr("Found: %1").arg(App.steamLabels.join(", ")) : qsTr("Steam is not installed on this computer."); on: App.settings.useSteam; onSwitched: on => App.setSetting("useSteam", on) }
            Toggle { width: parent.width; text: qsTr("Applications menu"); hint: qsTr("Games installed with apt, Flatpak, Snap or by hand."); on: App.settings.useMenu; onSwitched: on => App.setSetting("useMenu", on) }
            Toggle { width: parent.width; text: qsTr("Notice games I download"); hint: qsTr("Looks at new files in your Downloads folder, and asks before adding anything."); on: App.settings.arrivals; onSwitched: on => App.setSetting("arrivals", on) }
            Flow {
                width: parent.width; spacing: 8
                Btn { text: App.scanning ? qsTr("Looking…") : qsTr("Look for games now"); iconName: "refresh"; enabled: !App.scanning; onClicked: App.rescan() }
                Btn { text: qsTr("From another launcher…"); onClicked: root.importRequested() }
                Btn { text: qsTr("Bring back removed games"); flat: true; enabled: !App.scanning; onClicked: App.restoreRemoved() }
            }
        }

        Group {
            title: qsTr("Stores")
            Repeater {
                model: Stores.list
                Item {
                    id: shop
                    required property var modelData
                    width: parent.width; height: Math.max(texts.height, 40)
                    Column {
                        id: texts
                        anchors { left: parent.left; right: shopButtons.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                        spacing: 2
                        Txt { text: shop.modelData.name; font.weight: Font.Medium }
                        Txt {
                            width: parent.width; wrapMode: Text.Wrap; size: 13
                            soft: !shop.modelData.problem; color: shop.modelData.problem ? Theme.danger : Theme.muted
                            text: shop.modelData.obstacle || shop.modelData.problem
                                || (!shop.modelData.signedIn ? qsTr("Not connected")
                                    : shop.modelData.syncing ? qsTr("Reading your games…")
                                    : shop.modelData.account ? qsTr("Connected as %1").arg(shop.modelData.account) : qsTr("Connected"))
                        }
                    }
                    Row {
                        id: shopButtons
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        spacing: 8
                        Btn { visible: shop.modelData.signedIn; iconName: "refresh"; tip: qsTr("Read the list of games again"); enabled: !shop.modelData.syncing; onClicked: Stores.sync(shop.modelData.source) }
                        Btn { visible: shop.modelData.signedIn; text: qsTr("Sign out"); flat: true; enabled: !shop.modelData.syncing; onClicked: root.disconnectStore(shop.modelData) }
                        Btn { visible: !shop.modelData.signedIn; text: qsTr("Connect"); enabled: !shop.modelData.obstacle; onClicked: root.connectStore(shop.modelData.source) }
                    }
                }
            }
            Setting {
                label: qsTr("Folder for your games")
                Row {
                    width: parent.width; spacing: 8
                    Field { width: parent.width - pickGames.width - 8; value: App.settings.gamesDir; onEdited: text => App.setSetting("gamesDir", text) }
                    Btn { id: pickGames; text: qsTr("Choose…"); onClicked: { const d = App.chooseDir(qsTr("Folder for your games"), App.settings.gamesDir); if (d) App.setSetting("gamesDir", d) } }
                }
            }
            Toggle { width: parent.width; text: qsTr("Update games by itself"); hint: qsTr("When Grafite is open. A game you are playing is updated after you close it."); on: App.settings.autoUpdate; onSwitched: on => App.setSetting("autoUpdate", on) }
        }

        Group {
            title: qsTr("Windows games")
            Setting {
                label: qsTr("Run with"); hint: qsTr("Used by every game that does not choose its own.")
                Choice { width: 360; value: App.settings.defaultRunner; options: [{ id: "", name: App.runners.length ? qsTr("Automatic (%1)").arg(App.runners[0].name) : qsTr("Neither Proton nor Wine found") }].concat(App.runners); onPicked: id => App.setSetting("defaultRunner", id) }
            }
            Btn { text: qsTr("Proton versions…"); iconName: "download"; onClicked: root.protonsRequested() }
            Setting {
                label: qsTr("Folder for Windows files")
                Row {
                    width: parent.width; spacing: 8
                    Field { width: parent.width - pick.width - 8; value: App.settings.prefixRoot; onEdited: text => App.setSetting("prefixRoot", text) }
                    Btn { id: pick; text: qsTr("Choose…"); onClicked: { const d = App.chooseDir(qsTr("Folder for Windows files"), App.settings.prefixRoot); if (d) App.setSetting("prefixRoot", d) } }
                }
            }
            Column {
                spacing: 8
                ToolLine { name: "umu-launcher"; present: App.tools.umu; about: qsTr("Runs Proton outside Steam in the best way.") }
                ToolLine { name: "GameMode"; present: App.tools.gamemode; about: qsTr("Gives games priority.") }
                ToolLine { name: "MangoHud"; present: App.tools.mangohud; about: qsTr("Shows the frame rate.") }
                ToolLine { name: "Gamescope"; present: App.tools.gamescope; about: qsTr("Scaling and frame limit.") }
                ToolLine { name: "Winetricks"; present: App.tools.winetricks; about: qsTr("Adds Windows components.") }
            }
        }

        Group {
            title: qsTr("Emulators")
            Txt {
                width: parent.width; wrapMode: Text.Wrap; soft: true
                readonly property var ready: App.emulators.filter(e => e.installed).map(e => e.name)
                text: ready.length ? qsTr("Found: %1").arg(ready.join(", ")) : qsTr("None found. Install one and Grafite will use it for the ROMs you add: %1.").arg(App.emulators.map(e => e.name).join(", "))
            }
        }

        Group {
            title: qsTr("Move to another computer")
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("One file with games, hours, diary, collections, pictures, themes and settings. Accounts, licence and paired phones stay out.") }
            ProPart { part: "SavePart"; host: root; width: parent.width }
            Btn { visible: !Pro.included; text: qsTr("Open a library file…"); enabled: !Extras.transferring; onClicked: Extras.openLibrary() }
        }

        Group {
            title: "Grafite " + App.version
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Your library, themes and covers are in %1").arg(App.dataDir) }
            Btn { text: qsTr("Open the folder"); onClicked: App.openPath(App.dataDir) }
            Column {
                visible: !!Discover.release.version
                width: parent.width; spacing: 8
                Txt { width: parent.width; wrapMode: Text.Wrap; font.weight: Font.Medium; text: qsTr("Grafite %1 is out").arg(Discover.release.version || "") }
                Btn { primary: true; text: qsTr("See what is new"); onClicked: Discover.openPage(Discover.release.page) }
            }
            Toggle { width: parent.width; text: qsTr("Tell me about new versions of Grafite"); hint: qsTr("Asks GitHub once a day, while Grafite is open. Nothing is installed by itself."); on: App.settings.checkVersion; onSwitched: on => App.setSetting("checkVersion", on) }
            Btn { visible: !Discover.release.version; enabled: !Discover.checking; text: Discover.checking ? qsTr("Checking…") : qsTr("Check now"); onClicked: Discover.checkVersion() }
        }
    }
}
