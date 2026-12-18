pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Wi-Fi network list inside the control panel. Saved networks connect
// directly; new secured networks ask for a password first.
ColumnLayout {
    id: wifiPage
    required property var network
    signal backRequested()
    spacing: 8
    property string pendingSsid: ""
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
            required property var modelData
            width: ListView.view.width
            text: modelData.ssid + (modelData.secured ? " \uD83D\uDD12" : "")
                + "  " + modelData.strength + "%"
                + (modelData.active ? qsTr("  (connected)") : "")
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
        visible: wifiPage.pendingSsid !== ""
        Layout.fillWidth: true
        Label { text: qsTr("Password for %1").arg(wifiPage.pendingSsid) }
        TextField {
            id: passwordField
            Layout.fillWidth: true
            echoMode: TextInput.Password
            onAccepted: connectButton.clicked()
        }
        RowLayout {
            Button { text: qsTr("Cancel"); onClicked: wifiPage.pendingSsid = "" }
            Button {
                id: connectButton
                text: qsTr("Connect")
                enabled: passwordField.text.length > 0
                onClicked: {
                    wifiPage.network.connectTo(wifiPage.pendingSsid, passwordField.text)
                    wifiPage.pendingSsid = ""
                }
            }
        }
    }
}
