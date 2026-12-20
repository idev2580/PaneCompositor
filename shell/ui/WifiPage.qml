pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Wi-Fi network list inside the control panel. Saved networks connect
// directly; new secured networks ask for a password first. When
// NetworkManager asks for the password of a saved network (one saved by
// Plasma, for example), the same password box asks for it. Each row shows
// whether it is connecting, connected, or why the last attempt failed.
ColumnLayout {
    id: wifiPage
    required property var network
    signal backRequested()
    spacing: 8
    // New network chosen by the user that needs a password.
    property string pendingSsid: ""
    // Password rule of pendingSsid's network: "psk" or "wep".
    property string pendingKind: ""
    // Enterprise (802.1X) network the user tapped: it needs settings
    // (EAP method, identity) the panel cannot collect, so nothing is tried.
    property string setupSsid: ""
    readonly property string requestedSsid: network.passwordRequestSsid
    readonly property string passwordSsid: requestedSsid !== "" ? requestedSsid : pendingSsid
    onRequestedSsidChanged: if (requestedSsid !== "") {
        passwordField.text = ""
        // After the password box's visible binding has caught up.
        Qt.callLater(() => passwordField.forceActiveFocus())
    }
    Component.onCompleted: {
        network.scan()
        // A request that came while the page was closed.
        if (requestedSsid !== "") Qt.callLater(() => passwordField.forceActiveFocus())
    }
    RowLayout {
        Layout.fillWidth: true
        Button { text: qsTr("Back"); onClicked: wifiPage.backRequested() }
        Label { text: qsTr("Wi-Fi"); font.bold: true; Layout.fillWidth: true }
        Button { text: qsTr("Scan"); enabled: wifiPage.network.enabled; onClicked: wifiPage.network.scan() }
    }
    Label {
        visible: !wifiPage.network.enabled
        text: qsTr("Wi-Fi is off.")
    }
    ListView {
        objectName: "wifiNetworks"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: wifiPage.network.enabled ? wifiPage.network.networks : []
        delegate: ItemDelegate {
            id: networkRow
            required property var modelData
            width: ListView.view.width
            contentItem: ColumnLayout {
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: networkRow.modelData.ssid
                        + (networkRow.modelData.secured ? " \uD83D\uDD12" : "")
                        + "  " + networkRow.modelData.strength + "%"
                }
                Label {
                    objectName: "networkStatus"
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 12
                    visible: text !== ""
                    color: networkRow.modelData.error ? Theme.error : palette.text
                    text: networkRow.modelData.state === "connected" ? qsTr("Connected")
                        : networkRow.modelData.state === "connecting"
                            ? (wifiPage.requestedSsid === networkRow.modelData.ssid
                                ? qsTr("Waiting for password\u2026") : qsTr("Connecting\u2026"))
                        : networkRow.modelData.error ? qsTr("Failed: %1").arg(networkRow.modelData.error)
                        : wifiPage.setupSsid === networkRow.modelData.ssid && !networkRow.modelData.known
                            ? qsTr("Enterprise network: needs setup that the panel cannot do yet")
                        : ""
                }
            }
            onClicked: {
                // A tap on another network ends what the last tap started.
                wifiPage.setupSsid = ""
                wifiPage.pendingSsid = ""
                if (modelData.active) {
                    wifiPage.network.disconnectNetwork()
                } else if (modelData.enterprise && !modelData.known) {
                    wifiPage.setupSsid = modelData.ssid
                } else if (modelData.needsPassword && !modelData.known) {
                    wifiPage.pendingSsid = modelData.ssid
                    wifiPage.pendingKind = modelData.passwordKind || "psk"
                    passwordField.text = ""
                    Qt.callLater(() => passwordField.forceActiveFocus())
                } else {
                    wifiPage.network.connectTo(modelData.ssid, "")
                }
            }
        }
    }
    ColumnLayout {
        objectName: "wifiPassword"
        visible: wifiPage.passwordSsid !== ""
        Layout.fillWidth: true
        Label { text: qsTr("Password for %1").arg(wifiPage.passwordSsid) }
        TextField {
            id: passwordField
            // Selection on the main colour: the palette's highlight is the focus
            // ring colour (PanelWindow.qml).
            selectionColor: Theme.accent
            selectedTextColor: Theme.textOnAccent
            objectName: "wifiPasswordField"
            Layout.fillWidth: true
            echoMode: TextInput.Password
            // A new network's password follows the rules NetworkManager
            // checks: WPA-PSK 8 to 63 characters or 64 hex digits, WPA3
            // (SAE) any length, WEP a key or a passphrase of up to 64
            // characters. A password NetworkManager asks for itself may be
            // any secret (802.1X too), so it is not checked.
            validator: RegularExpressionValidator {
                regularExpression: wifiPage.requestedSsid !== "" || wifiPage.pendingKind === "sae" ? /.+/
                    : wifiPage.pendingKind === "wep" ? /.{1,64}/
                    : /.{8,63}|[0-9a-fA-F]{64}/
            }
            onAccepted: connectButton.clicked()
        }
        RowLayout {
            Button {
                text: qsTr("Cancel")
                onClicked: {
                    if (wifiPage.requestedSsid !== "") wifiPage.network.cancelPasswordRequest()
                    else wifiPage.pendingSsid = ""
                }
            }
            Button {
                id: connectButton
                objectName: "wifiConnectButton"
                text: qsTr("Connect")
                enabled: passwordField.acceptableInput
                onClicked: {
                    if (wifiPage.requestedSsid !== "") {
                        wifiPage.network.providePassword(passwordField.text)
                    } else {
                        wifiPage.network.connectTo(wifiPage.pendingSsid, passwordField.text)
                        wifiPage.pendingSsid = ""
                    }
                    passwordField.text = ""
                }
            }
        }
    }
    Button {
        objectName: "hiddenNetworkButton"
        visible: !hiddenForm.visible
        enabled: wifiPage.network.enabled
        text: qsTr("Hidden Network\u2026")
        onClicked: hiddenForm.visible = true
    }
    HiddenNetworkForm {
        id: hiddenForm
        objectName: "hiddenNetworkForm"
        visible: false
        network: wifiPage.network
        onCloseRequested: visible = false
    }
}
