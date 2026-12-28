import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Grafite Pro: cosa aggiunge e, nelle copie che lo contengono, il posto in cui si regola tutto.
Flickable {
    id: root
    property var extra: null // la parte di Pro che sta nella finestra
    contentHeight: column.height + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}

    // Senza Pro è una presentazione, su due colonne.
    component Feature: Column {
        property string name
        property string about
        property string iconName
        width: Pro.active || column.width < 620 ? column.width : (column.width - 40) / 2; spacing: 6
        Row {
            spacing: 12
            Icon { name: iconName; size: 22; anchors.verticalCenter: parent.verticalCenter }
            Txt { text: name; size: 17; font.weight: Font.DemiBold }
        }
        Txt { text: about; soft: true; width: parent.width; wrapMode: Text.Wrap }
        ProPart { part: "FeatureOptions"; host: root; values: ({ feature: parent.iconName }); wanted: Pro.active; width: parent.width }
    }

    Column {
        id: column
        x: 28; y: 28
        width: Math.min(root.width - 56, Pro.active ? 640 : 860)
        spacing: 32
        Column {
            width: parent.width; spacing: 8
            Txt { text: "Grafite Pro"; size: 34; font.weight: Font.Bold }
            ProPart { part: "LicenceStatus"; host: root; width: parent.width }
            Txt { visible: !Pro.included; width: parent.width; wrapMode: Text.Wrap; size: 16; text: qsTr("Fourteen extras for people who play often. Everything else in Grafite stays free.") }
            Txt { visible: !Pro.included; width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("This copy was built from the public source code, which does not contain Grafite Pro. The ready-made package does. Your library stays the same if you change from one to the other.") }
        }
        ProPart { part: "LicenceEntry"; host: root; width: Math.min(parent.width, 640) }
        Flow {
            width: parent.width; spacing: Pro.active ? 36 : 40
            Feature {
                iconName: "history"; name: qsTr("Save backups")
                about: qsTr("When you stop playing, Grafite copies your saves and keeps their history. If something goes wrong, go back to how they were.")
            }
            Feature {
                iconName: "gamepad"; name: qsTr("Controller mode")
                about: qsTr("Your games full screen, picked with a gamepad, from the sofa. Keyboard: F11.")
            }
            Feature {
                iconName: "phone"; name: qsTr("Phone remote")
                about: qsTr("Start and stop your games from the phone, without getting up. Nothing to install: it opens a page, only on your home network.")
            }
            Feature {
                iconName: "stats"; name: qsTr("Statistics and your year")
                about: qsTr("When you play, how much and what, with a picture of the year to keep or share.")
            }
            Feature {
                iconName: "target"; name: qsTr("Goals")
                about: qsTr("Finish twelve games this year, or play no more than ten hours a week. Grafite keeps count and tells you when you get there.")
            }
            Feature {
                iconName: "bookmark"; name: qsTr("Wishlist")
                about: qsTr("The games you would like, with their price on Steam and the lowest one seen. When one goes on sale, you know.")
            }
            Feature {
                iconName: "image"; name: qsTr("Album")
                about: qsTr("The screenshots you take while playing, sorted by game by themselves.")
            }
            Feature {
                iconName: "book"; name: qsTr("Diary")
                about: qsTr("When you stop, two words on where you left off. The next time, Grafite reminds you.")
            }
            Feature {
                iconName: "sliders"; name: qsTr("Launch profiles")
                about: qsTr("The same game started in different ways: for the TV, on battery, with mods. In the Launch tab of each game.")
            }
            Feature {
                iconName: "filter"; name: qsTr("Smart collections")
                about: qsTr("They fill by themselves with the rules you choose: never started, short on disk, not played for a year.")
            }
            Feature {
                iconName: "moon"; name: qsTr("Focus")
                about: qsTr("While you play there are no notifications and the screen does not turn off. When you stop, everything goes back to how it was.")
            }
            Feature {
                iconName: "download"; name: qsTr("Downloads at the right time")
                about: qsTr("Only in the hours you choose, for example at night. When they finish, the computer can turn off by itself.")
            }
            Feature {
                iconName: "box"; name: qsTr("Move house")
                about: qsTr("Your whole library in one file: hours, diary, collections, pictures, themes, saves. Open it on the new computer.")
            }
            Feature {
                iconName: "drop"; name: qsTr("Colors from the game")
                about: qsTr("On the page of a game, Grafite takes a hint of color from its cover. Text stays just as easy to read.")
            }
        }
        ProPart { part: "LicenceEnd"; host: root; width: parent.width }
    }
}
