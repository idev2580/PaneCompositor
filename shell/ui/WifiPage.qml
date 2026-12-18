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
    readonly property string requestedSsid: network.passwordRequestSsid
    readonly property string passwordSsid: requestedSsid !== "" ? requestedSsid : pendingSsid
    onRequestedSsidChanged: if (requestedSsid !== "") {
        passwordField.text = ""
        passwordField.forceActiveFocus()
    }
    Component.onCompleted: network.scan()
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
                    color: networkRow.modelData.error ? "#d32f2f" : palette.text
                    text: networkRow.modelData.state === "connected" ? qsTr("Connected")
                        : networkRow.modelData.state === "connecting"
                            ? (wifiPage.requestedSsid === networkRow.modelData.ssid
                                ? qsTr("Waiting for password\u2026") : qsTr("Connecting\u2026"))
                        : networkRow.modelData.error ? qsTr("Failed: %1").arg(networkRow.modelData.error)
                        : ""
                }
            }
            onClicked: {
                if (modelData.active) {
                    wifiPage.network.disconnectNetwork()
                } else if (modelData.secured && !modelData.known) {
                    wifiPage.pendingSsid = modelData.ssid
                    passwordField.text = ""
                    passwordField.forceActiveFocus()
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
            Layout.fillWidth: true
            echoMode: TextInput.Password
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
                text: qsTr("Connect")
                enabled: passwordField.text.length > 0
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
}
