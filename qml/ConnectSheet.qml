import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

// Collega un negozio: programma che serve, pagina di accesso, codice.
Sheet {
    id: root
    property int source: -1
    property string phase: "pick" // pick, tool, page, busy
    property string error
    property string used         // codice già provato, o già negli appunti prima di cominciare
    property bool visited: false // la pagina di accesso è stata aperta
    readonly property var store: Stores.list.find(s => s.source === source) || ({})
    signal connected(int source)

    function start(which) { choose(which === undefined ? -1 : which); open() }
    function choose(which) {
        source = which; error = ""; visited = false; code.text = ""
        phase = which < 0 ? "pick" : store.hasTool ? "page" : "tool"
    }
    function openPage() { error = ""; used = Stores.codeInClipboard(source); Stores.openSignIn(source) }
    function send(text) { error = ""; phase = "busy"; Stores.signIn(source, text) }
    // Gli appunti si guardano solo qui, e solo per cercare un codice di accesso.
    function lookAtClipboard() {
        if (!opened || phase !== "page" || !visited) return
        const found = Stores.codeInClipboard(source)
        if (found && found !== used) { used = found; send(found) }
    }

    title: source < 0 ? qsTr("Connect a store") : qsTr("Connect %1").arg(store.name || "")
    width: Math.min(parent.width - 48, 560)

    Connections {
        target: Stores
        enabled: root.opened
        function onToolReady(source, error) { if (source !== root.source) return; root.error = error; root.phase = error ? "tool" : "page" }
        function onSignInOpened(source, error) { if (source !== root.source) return; root.error = error; root.visited = !error || root.visited }
        function onSignedIn(source, error) {
            if (source !== root.source) return
            if (error) { root.error = error; root.phase = "page" } else { root.close(); root.connected(source) }
        }
        function onClipboardChanged() { root.lookAtClipboard() }
    }
    Connections { target: Qt.application; function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive) root.lookAtClipboard() } }

    Column {
        width: parent.width; spacing: 16

        Column {
            visible: root.phase === "pick"
            width: parent.width; spacing: 10
            Repeater {
                model: Stores.list
                Way {
                    required property var modelData
                    text: modelData.name; iconName: modelData.signedIn ? "check" : "store"
                    enabled: !modelData.signedIn && !modelData.obstacle
                    hint: modelData.obstacle || (modelData.signedIn ? (modelData.account ? qsTr("Connected as %1").arg(modelData.account) : qsTr("Connected")) : qsTr("Install and update the games you own there"))
                    onClicked: root.choose(modelData.source)
                }
            }
        }

        Column {
            visible: root.phase === "tool" || (root.phase === "busy" && !root.store.hasTool)
            width: parent.width; spacing: 12
            Txt {
                width: parent.width; wrapMode: Text.Wrap
                text: qsTr("Grafite talks to %1 through %2, a free program made by volunteers. It has to be downloaded once: %3 from %4.")
                    .arg(root.store.name || "").arg(root.store.tool || "").arg(App.size(root.store.toolBytes || 0)).arg(root.store.toolHost || "")
            }
            Txt { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("Before using it, Grafite checks that it is exactly the expected file.") }
            Btn { flat: true; text: qsTr("See the project page"); onClicked: Qt.openUrlExternally(root.store.project) }
        }

        Column {
            visible: root.phase === "page" || (root.phase === "busy" && !!root.store.hasTool)
            width: parent.width; spacing: 14
            component Step: Row {
                property int number
                property string text
                width: parent.width; spacing: 12
                Txt { width: 16; text: parent.number; font.weight: Font.DemiBold }
                Txt { width: parent.width - 28; wrapMode: Text.Wrap; text: parent.text }
            }
            Step { number: 1; text: qsTr("Open the %1 page and sign in there. Your password stays between you and them: Grafite never sees it.").arg(root.store.name || "") }
            Step {
                number: 2
                text: root.source === 3 ? qsTr("At the end you see a page with a few lines of code. Select all of it and copy it.")
                    : root.source === 4 ? qsTr("At the end you see an empty page. Copy its address from the address bar.")
                    : qsTr("At the end you are on an Amazon page. Copy its address from the address bar.")
            }
            Step { number: 3; text: qsTr("Come back here: Grafite notices what you copied. If it does not, paste it below.") }
            Field {
                id: code
                width: parent.width; enabled: root.phase === "page"
                placeholderText: root.source === 3 ? qsTr("Paste the text of the page") : qsTr("Paste the address of the page")
                onAccepted: if (text) root.send(text)
            }
        }

        Txt { visible: !!root.error; width: parent.width; wrapMode: Text.Wrap; color: Theme.danger; text: root.error }
    }

    buttons: [
        Btn { text: root.phase === "pick" ? qsTr("Close") : qsTr("Cancel"); flat: true; onClicked: root.close() },
        Btn { visible: root.phase === "tool"; primary: true; text: qsTr("Download %1").arg(root.store.tool || ""); onClicked: { root.error = ""; root.phase = "busy"; Stores.fetchTool(root.source) } },
        Btn { visible: root.phase === "page"; primary: !code.text; text: root.visited ? qsTr("Open the page again") : qsTr("Open the sign-in page"); onClicked: root.openPage() },
        Btn { visible: root.phase === "page" && !!code.text; primary: true; text: qsTr("Sign in"); onClicked: root.send(code.text) },
        Btn { visible: root.phase === "busy"; primary: true; enabled: false; text: root.store.hasTool ? qsTr("Signing in…") : qsTr("Downloading…") }
    ]
}
