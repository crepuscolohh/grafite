import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Flickable {
    id: root
    signal back()
    signal menuFor(string id)
    signal logRequested(string id)
    signal collectionRequested(string id)
    signal proRequested()
    signal diagnosisRequested(string id)
    signal componentsRequested(string id)
    signal openRequested(string id)
    readonly property var facts: Discover.facts
    readonly property var game: App.current
    readonly property bool steam: game.kind === 2
    readonly property var task: Stores.tasks[game.id] || null
    readonly property bool windows: game.kind === 1
    readonly property bool rom: game.kind === 3
    property var played: []
    function set(field, value) { App.update(game.id, field, value) }
    function refresh() { played = game.id ? App.sessions(game.id) : [] }

    onGameChanged: refresh()
    contentHeight: body.y + body.height + 32
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}

    Cover { id: hero; width: root.width; height: 320; corner: 0; kind: "hero"; file: root.game.hero || ""; title: root.game.title || ""; ready: root.game.availability === 0 }
    Rectangle {
        anchors.fill: hero
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.1) }
            GradientStop { position: 0.5; color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.35) }
            GradientStop { position: 1; color: Theme.background }
        }
    }
    Btn { x: 28; y: 16; iconName: "back"; text: qsTr("Library"); onClicked: root.back() }

    Row {
        id: title
        x: 28
        anchors { bottom: hero.bottom; bottomMargin: 8 }
        spacing: 24
        Cover { width: 128; height: 192; file: root.game.cover || ""; icon: root.game.icon || ""; title: root.game.title || ""; ready: root.game.availability === 0 }
        Column {
            anchors.bottom: parent.bottom
            spacing: 16
            Txt { text: root.game.title || ""; size: 34; font.weight: Font.DemiBold; width: root.width - 220; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Row {
                spacing: 10
                Btn {
                    visible: !!root.task && root.task.state !== 5; height: 44; primary: visible && root.task.state >= 3
                    enabled: visible && root.task.state !== 2
                    readonly property bool going: visible && root.task.state < 3
                    iconName: going ? "pause" : "download"; text: going ? qsTr("Pause") : qsTr("Resume")
                    onClicked: going ? Stores.pause(root.game.id) : Stores.resume(root.game.id)
                }
                Btn {
                    visible: !root.task
                    primary: !root.game.running; height: 44
                    enabled: root.game.availability !== 1
                    iconName: root.game.running ? "stop" : root.game.availability === 2 ? "download" : "play"
                    text: root.game.running ? qsTr("Stop") : root.game.availability === 2 ? qsTr("Install") : qsTr("Play")
                    onClicked: root.game.running ? App.stop(root.game.id) : App.play(root.game.id)
                }
                ProPart { part: "ProfileButton"; host: root }
                Btn {
                    visible: !root.task && !!root.game.updatable && !root.game.running; height: 44
                    iconName: "download"; text: qsTr("Update"); onClicked: Stores.update(root.game.id)
                }
                Btn { height: 44; width: 44; iconName: root.game.favorite ? "heart-full" : "heart"; tip: root.game.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites"); onClicked: root.set("favorite", !root.game.favorite) }
                Btn { height: 44; width: 44; iconName: "more"; tip: qsTr("More actions"); onClicked: root.menuFor(root.game.id) }
            }
        }
    }

    Column {
        id: body
        x: 28; y: hero.height + 16
        width: Math.min(root.width - 56, 980)
        spacing: 22

        Txt {
            visible: root.game.availability === 1
            width: parent.width; wrapMode: Text.Wrap; color: Theme.danger
            text: qsTr("This game is not available: its disk is not connected, or its files were moved. It stays in your library and will be ready again when the files are back.")
        }

        Column {
            visible: !!root.task
            width: Math.min(parent.width, 520); spacing: 8
            Bar { visible: !!root.task && root.task.state !== 5; width: parent.width; percent: root.task ? root.task.percent : -1; paused: !!root.task && root.task.state !== 1 }
            Txt { width: parent.width; text: root.task ? [root.task.text, root.task.detail].filter(t => t).join(", ") : "" }
        }

        Tabs { id: tabs; names: Pro.included ? [qsTr("Overview"), qsTr("Launch"), qsTr("Saves"), qsTr("Appearance")] : [qsTr("Overview"), qsTr("Launch"), qsTr("Appearance")] }

        // Panoramica
        Column {
            visible: tabs.index === 0
            width: parent.width; spacing: 24
            Flow {
                width: parent.width; spacing: 16
                Choice { width: 180; value: root.game.status || 0; options: [{ id: 0, name: qsTr("No status") }, { id: 1, name: qsTr("To play") }, { id: 2, name: qsTr("Playing") }, { id: 3, name: qsTr("Finished") }, { id: 4, name: qsTr("Given up") }]; onPicked: id => root.set("status", id); Accessible.name: qsTr("Status") }
                Stars { rating: root.game.rating || 0; onPicked: rating => root.set("rating", rating) }
                Repeater { // lo stesso gioco in un altro negozio
                    model: root.game.twins || []
                    Btn { required property var modelData; flat: true; iconName: modelData.ready ? "check" : "store"; text: qsTr("Also on %1").arg(App.sourceName(modelData.source)); onClicked: root.openRequested(modelData.id) }
                }
            }
            Txt { visible: text; width: Math.min(parent.width, 760); wrapMode: Text.Wrap; lineHeight: 1.25; text: root.facts.about || "" }
            Flow {
                width: parent.width; spacing: 40
                component Fact: Column {
                    property string name
                    property string value
                    spacing: 2
                    Txt { text: parent.name; soft: true; size: 13 }
                    Txt { text: parent.value; size: 17; font.weight: Font.Medium }
                }
                Fact { name: qsTr("Time played"); value: App.duration(root.game.playSeconds || 0) }
                Fact { name: qsTr("Last played"); value: App.when(root.game.lastPlayed || 0) }
                Fact { name: qsTr("Size on disk"); value: App.size(root.game.sizeBytes || 0); visible: (root.game.sizeBytes || 0) > 0 }
                Fact { name: qsTr("Comes from"); value: App.sourceName(root.game.source || 0) }
                Fact { name: qsTr("Made for"); value: root.game.kind === 0 ? "Linux" : "Windows"; visible: !!root.game.store }
                Fact { name: qsTr("Runs with"); value: root.game.runnerName || qsTr("Nothing installed"); visible: root.windows }
                Fact { name: qsTr("Made by"); value: root.facts.by || ""; visible: !!value }
                Fact { name: qsTr("Genre"); value: root.facts.genres || ""; visible: !!value }
                Fact { name: qsTr("Released"); value: root.facts.released || ""; visible: !!value }
                Fact { name: "Metacritic"; value: root.facts.score || ""; visible: !!root.facts.score }
                Fact { name: qsTr("Controller"); value: qsTr("Fully supported"); visible: !!root.facts.controller }
            }
            Column {
                visible: !!root.game.id && root.game.source !== 1 && !root.facts.known
                width: Math.min(parent.width, 640); spacing: 8
                Btn { enabled: !Discover.looking; iconName: "search"; text: Discover.looking ? qsTr("Looking it up…") : qsTr("Look up information and news"); onClicked: Discover.look(root.game.id) }
                Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; size: 13; text: root.facts.missing ? qsTr("The Steam catalogue has no game with exactly this name.") : qsTr("Sends the name of this game to the public Steam catalogue, and its Steam number to ProtonDB.") }
            }
            Setting {
                visible: !!root.facts.proton
                label: qsTr("On Linux, according to ProtonDB")
                Btn { text: root.facts.protonName || ""; iconName: "wrench"; tip: qsTr("Read what other players say"); onClicked: Discover.openPage(root.facts.protonPage) }
            }
            Achievements { width: parent.width }
            ProPart { part: "DiaryPart"; host: root; width: Math.min(parent.width, 640) }
            Setting {
                label: qsTr("Collections")
                Flow {
                    width: parent.width; spacing: 8
                    Repeater {
                        model: App.collections.filter(c => !c.smart)
                        Btn {
                            required property var modelData
                            readonly property bool member: (root.game.collections || []).indexOf(modelData.id) >= 0
                            text: modelData.name; iconName: member ? "check" : "plus"; flat: !member
                            onClicked: App.setInCollection(root.game.id, modelData.id, !member)
                        }
                    }
                    Btn { text: qsTr("New collection…"); iconName: "tag"; flat: true; onClicked: root.collectionRequested(root.game.id) }
                }
            }
            ProPart { part: "GameAlbum"; host: root; width: parent.width }
            Setting {
                label: qsTr("Notes")
                Area { width: parent.width; height: Math.max(90, implicitHeight); value: root.game.notes || ""; placeholderText: qsTr("Where you left off, codes, things to remember…"); onEdited: text => root.set("notes", text) }
            }
            Setting {
                label: qsTr("News")
                visible: (root.facts.news || []).length > 0
                Column {
                    width: Math.min(parent.width, 760); spacing: 2
                    Repeater {
                        model: root.facts.news || []
                        AbstractButton {
                            id: story
                            required property var modelData
                            width: parent.width; height: Math.round(34 * Theme.fontScale); hoverEnabled: true
                            Accessible.name: modelData.title
                            onClicked: Discover.openPage(modelData.url)
                            contentItem: Item {
                                Txt { anchors { left: parent.left; right: storyDate.left; rightMargin: 16; verticalCenter: parent.verticalCenter } text: story.modelData.title; font.underline: story.hovered; wrapMode: Text.WrapAnywhere; maximumLineCount: 1 }
                                Txt { id: storyDate; anchors { right: parent.right; verticalCenter: parent.verticalCenter } soft: true; size: 13; text: story.modelData.when }
                            }
                            background: Rectangle { color: "transparent"; radius: Theme.radius; border.width: story.visualFocus ? 2 : 0; border.color: Theme.accent }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                    }
                }
            }
            Setting {
                label: qsTr("Latest sessions")
                visible: root.played.length > 0
                Column {
                    width: Math.min(parent.width, 420); spacing: 6
                    Repeater {
                        model: root.played
                        Item {
                            required property var modelData
                            width: parent.width; height: 22
                            Txt { text: modelData.when; soft: true }
                            Txt { text: modelData.length; anchors.right: parent.right }
                        }
                    }
                }
            }
        }

        // Avvio
        Column {
            visible: tabs.index === 1 && root.steam
            width: Math.min(parent.width, 640); spacing: 16
            Txt { width: parent.width; wrapMode: Text.Wrap; text: qsTr("Steam starts this game, so its launch options and the Proton version are set there. Grafite opens Steam in the background when needed.") }
            Btn { text: qsTr("Show in Steam"); onClicked: App.openInSteam(root.game.id) }
        }
        ProPart { part: "ProfilesPart"; host: root; wanted: tabs.index === 1 && !root.steam; width: Math.min(parent.width, 640) }
        Column {
            visible: tabs.index === 1 && !root.steam
            width: Math.min(parent.width, 640); spacing: 20

            Txt { visible: !!root.game.store; width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("The program to start is chosen by the store. What you write here is added to it.") }
            Setting {
                visible: !root.game.store
                label: root.rom ? qsTr("Game file") : qsTr("Program")
                Row {
                    width: parent.width; spacing: 8
                    Field { width: parent.width - browse.width - 8; value: root.game.program || ""; onEdited: text => root.set("program", text) }
                    Btn { id: browse; text: qsTr("Choose…"); onClicked: { const f = App.chooseFile(qsTr("Choose the game's file"), root.game.program); if (f) root.set("program", f) } }
                }
            }
            Setting {
                visible: root.windows
                label: qsTr("Run with")
                Choice {
                    width: parent.width
                    value: root.game.runner || ""
                    options: [{ id: "", name: qsTr("Default") }].concat(App.runners)
                    onPicked: id => root.set("runner", id)
                }
            }
            Setting {
                visible: root.rom
                label: qsTr("Emulator")
                Choice {
                    width: parent.width
                    value: root.game.runner || ""
                    options: [{ id: "", name: qsTr("Choose by file type") }].concat(App.emulators.filter(e => e.installed))
                    onPicked: id => root.set("runner", id)
                }
            }
            Setting {
                label: qsTr("Arguments")
                Field { width: parent.width; value: root.game.arguments || ""; placeholderText: "-windowed -lang it"; onEdited: text => root.set("arguments", text) }
            }
            Setting {
                label: qsTr("Launch options")
                hint: qsTr("Same syntax as Steam: %command% stands for the game.")
                Field { width: parent.width; value: root.game.launchOptions || ""; placeholderText: "DXVK_HUD=fps %command% -novid"; onEdited: text => root.set("launchOptions", text) }
            }
            Column {
                width: parent.width; spacing: 4
                Toggle { width: parent.width; text: "GameMode"; hint: App.tools.gamemode ? qsTr("Gives the game priority over other programs.") : qsTr("Not installed. Package: %1").arg("gamemode"); enabled: App.tools.gamemode; on: !!root.game.gamemode; onSwitched: on => root.set("gamemode", on) }
                Toggle { width: parent.width; text: "MangoHud"; hint: App.tools.mangohud ? qsTr("Shows frame rate and temperatures over the game.") : qsTr("Not installed. Package: %1").arg("mangohud"); enabled: App.tools.mangohud; on: !!root.game.mangohud; onSwitched: on => root.set("mangohud", on) }
                Toggle { width: parent.width; text: "Gamescope"; hint: App.tools.gamescope ? qsTr("Runs the game in its own screen, with scaling and a frame limit.") : qsTr("Not installed. Package: %1").arg("gamescope"); enabled: App.tools.gamescope; on: !!root.game.gamescope; onSwitched: on => root.set("gamescope", on) }
                Field { visible: !!root.game.gamescope && !!App.tools.gamescope; width: parent.width; value: root.game.gamescopeArgs || ""; placeholderText: "-W 1920 -H 1080 -r 60 -f"; onEdited: text => root.set("gamescopeArgs", text) }
                Toggle { visible: !root.windows && !root.rom; width: parent.width; text: qsTr("Open in a terminal"); hint: qsTr("For games that run as text."); on: !!root.game.terminal; onSwitched: on => root.set("terminal", on) }
            }
            Setting {
                label: qsTr("Frame limit")
                hint: qsTr("Less heat and noise, steadier motion. It works with Windows games, and with any game that uses MangoHud or Gamescope.")
                Choice { width: 220; value: root.game.fpsLimit || 0; options: [0, 30, 40, 48, 60, 72, 75, 90, 120, 144, 165, 240].map(n => ({ id: n, name: n ? n + " FPS" : qsTr("No limit") })); onPicked: id => root.set("fpsLimit", id) }
            }
            Setting {
                visible: App.gpus.length > 1 || !!root.game.gpu
                label: qsTr("Graphics card")
                Choice { width: parent.width; value: root.game.gpu || ""; options: [{ id: "", name: qsTr("The system chooses") }].concat(App.gpus); onPicked: id => root.set("gpu", id) }
            }
            Setting {
                label: qsTr("Before and after the game")
                hint: qsTr("Commands to run before it starts and after it closes, for example to change the screen resolution.")
                Column {
                    width: parent.width; spacing: 8
                    Field { width: parent.width; font.family: "monospace"; value: root.game.beforeRun || ""; placeholderText: qsTr("Before"); Accessible.name: placeholderText; onEdited: text => root.set("beforeRun", text) }
                    Field { width: parent.width; font.family: "monospace"; value: root.game.afterRun || ""; placeholderText: qsTr("After"); Accessible.name: placeholderText; onEdited: text => root.set("afterRun", text) }
                }
            }
            Setting {
                label: qsTr("Environment variables")
                hint: qsTr("One per line, as NAME=value.")
                Area { width: parent.width; height: Math.max(72, implicitHeight); font.family: "monospace"; value: root.game.environment || ""; onEdited: text => root.set("environment", text) }
            }
            Setting {
                label: qsTr("Start in this folder")
                Row {
                    width: parent.width; spacing: 8
                    Field { width: parent.width - dirBrowse.width - 8; value: root.game.workingDir || ""; placeholderText: qsTr("The game's own folder"); onEdited: text => root.set("workingDir", text) }
                    Btn { id: dirBrowse; text: qsTr("Choose…"); onClicked: { const d = App.chooseDir(qsTr("Start in this folder"), root.game.workingDir || root.game.installDir); if (d) root.set("workingDir", d) } }
                }
            }
            Setting {
                visible: root.windows
                label: qsTr("Windows files (prefix)")
                hint: qsTr("Each game has its own copy of Windows folders, so games cannot break each other.")
                Column {
                    width: parent.width; spacing: 10
                    Row {
                        width: parent.width; spacing: 8
                        Field { width: parent.width - prefixBrowse.width - 8; value: root.game.prefix || ""; placeholderText: root.game.prefixPath || ""; onEdited: text => root.set("prefix", text) }
                        Btn { id: prefixBrowse; text: qsTr("Choose…"); onClicked: { const d = App.chooseDir(qsTr("Windows files (prefix)"), root.game.prefixPath); if (d) root.set("prefix", d) } }
                    }
                    Flow {
                        width: parent.width; spacing: 8
                        Btn { text: qsTr("Run another program here…"); onClicked: App.prefixTool(root.game.id, "run") }
                        Btn { text: qsTr("Wine settings"); onClicked: App.prefixTool(root.game.id, "winecfg") }
                        Btn { text: qsTr("Add components…"); onClicked: root.componentsRequested(root.game.id) }
                        Btn { text: "Winetricks"; enabled: App.tools.winetricks || App.tools.umu; onClicked: App.prefixTool(root.game.id, "winetricks") }
                        Btn { text: qsTr("Open the folder"); onClicked: App.openPath(root.game.prefixPath) }
                    }
                }
            }
            Setting {
                label: qsTr("What will be run")
                TextEdit {
                    width: parent.width; readOnly: true; selectByMouse: true; wrapMode: TextEdit.WrapAnywhere
                    text: root.game.command || ""; color: Theme.muted; selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                    font.family: "monospace"; font.pixelSize: Math.round(13 * Theme.fontScale)
                }
            }
            Flow {
                width: parent.width; spacing: 8
                Btn { text: qsTr("Why does it not start?"); iconName: "wrench"; enabled: !root.game.running && root.game.availability !== 2; onClicked: root.diagnosisRequested(root.game.id) }
                Btn { visible: !!root.game.hasLog; text: qsTr("Show the log of the last run"); flat: true; onClicked: root.logRequested(root.game.id) }
            }
        }

        ProPart { part: "SavesTab"; host: root; wanted: tabs.index === 2 && root.visible; width: Math.min(parent.width, 720) }

        // Aspetto
        Column {
            visible: tabs.index === tabs.names.length - 1
            width: parent.width; spacing: 20
            Setting {
                label: qsTr("Name"); width: Math.min(parent.width, 640)
                Field { width: parent.width; value: root.game.title || ""; onEdited: text => root.set("title", text) }
            }
            Setting {
                label: qsTr("Pictures")
                Flow {
                    width: parent.width; spacing: 8
                    Btn { text: qsTr("Choose a cover…"); onClicked: App.chooseArt(root.game.id, "cover") }
                    Btn { text: qsTr("Choose a banner…"); onClicked: App.chooseArt(root.game.id, "hero") }
                    Btn { text: qsTr("Restore the original"); flat: true; onClicked: App.resetArt(root.game.id) }
                }
            }
            Setting {
                label: qsTr("Search online")
                hint: qsTr("Looks for this name in the public Steam catalogue. Click a cover to use it.")
                Column {
                    width: parent.width; spacing: 14
                    Row {
                        width: Math.min(parent.width, 640); spacing: 8
                        Field { id: query; width: parent.width - go.width - 8; iconName: "search"; value: root.game.title || ""; onAccepted: App.searchArt(text) }
                        Btn { id: go; text: App.artBusy ? qsTr("Searching…") : qsTr("Search"); enabled: !App.artBusy && !!query.text; onClicked: App.searchArt(query.text) }
                    }
                    Flow {
                        width: parent.width; spacing: 14
                        Repeater {
                            model: App.art
                            AbstractButton {
                                id: match
                                required property var modelData
                                width: 120; height: 210
                                Accessible.name: modelData.name
                                onClicked: App.applyArt(root.game.id, modelData.cover, modelData.hero)
                                contentItem: Column {
                                    spacing: 6
                                    Image { width: 120; height: 180; source: match.modelData.cover; asynchronous: true; fillMode: Image.PreserveAspectCrop; sourceSize.width: 240
                                        Rectangle { anchors.fill: parent; color: "transparent"; border.width: match.hovered || match.visualFocus ? 3 : 0; border.color: Theme.accent } }
                                    Txt { text: match.modelData.name; size: 13; width: 120 }
                                }
                                background: null
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                            }
                        }
                    }
                }
            }
        }
    }
}
