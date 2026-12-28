import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// I giochi che Epic regala in questi giorni. L'elenco si chiede solo aprendo la pagina.
Flickable {
    id: root
    signal connectRequested()
    contentHeight: column.height + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Scroll {}
    onVisibleChanged: if (visible) Discover.loadFreeGames()

    component Gift: Column {
        id: gift
        property var item: ({})
        width: Math.min(400, (column.width - 24) / 2); spacing: 10
        Picture { width: parent.width; height: Math.round(width * 9 / 16); radius: Theme.radius; source: gift.item.image || "" }
        Txt { width: parent.width; wrapMode: Text.Wrap; text: gift.item.title || ""; size: 17; font.weight: Font.DemiBold }
        Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: gift.item.when || "" }
        Btn { visible: !!gift.item.now && !gift.item.owned; primary: true; text: qsTr("Get it on Epic"); onClicked: Discover.openPage(gift.item.page) }
        Txt { visible: !!gift.item.owned; text: qsTr("Already in your library") }
    }

    Column {
        id: column
        x: 28; y: 28
        width: Math.min(root.width - 56, 860)
        spacing: 28
        Column {
            width: parent.width; spacing: 8
            Txt { text: qsTr("Free games"); size: 26; font.weight: Font.DemiBold }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Epic Games gives away games for a few days. You take them on its site with your account, and they stay yours. Then they appear here with your other Epic games.") }
        }
        Txt { visible: Discover.freeBusy && !Discover.freeGames.length; soft: true; text: qsTr("Reading the list…") }
        Column {
            visible: !!Discover.freeError
            width: parent.width; spacing: 10
            Txt { width: parent.width; wrapMode: Text.Wrap; color: Theme.danger; text: qsTr("The list could not be read: %1").arg(Discover.freeError) }
            Btn { text: qsTr("Try again"); onClicked: Discover.loadFreeGames() }
        }
        Txt { visible: !Discover.freeBusy && !Discover.freeError && !Discover.freeGames.length; soft: true; text: qsTr("There is nothing free right now.") }
        Flow { width: parent.width; spacing: 24; Repeater { model: Discover.freeGames.filter(g => g.now); Gift { required property var modelData; item: modelData } } }
        Column {
            visible: Discover.freeGames.some(g => !g.now)
            width: parent.width; spacing: 16
            Txt { text: qsTr("Coming soon"); size: 18; font.weight: Font.DemiBold }
            Flow { width: parent.width; spacing: 24; Repeater { model: Discover.freeGames.filter(g => !g.now); Gift { required property var modelData; item: modelData } } }
        }
        Toggle { width: Math.min(parent.width, 640); text: qsTr("Tell me when there are new ones"); hint: qsTr("While Grafite is open, asks Epic for the list a few times a day. Sends only your country."); on: App.settings.freeAlerts; onSwitched: on => App.setSetting("freeAlerts", on) }
        Btn { visible: Stores.list.some(s => s.source === 3 && !s.signedIn && !s.obstacle); text: qsTr("Connect Epic Games"); iconName: "store"; onClicked: root.connectRequested() }
    }
}
