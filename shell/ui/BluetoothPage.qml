pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Bluetooth device list inside the control panel. Discovery runs while
// the page is open. Pairing questions from the daemon's agent are shown
// at the bottom.
ColumnLayout {
    id: bluetoothPage
    required property var bluetooth
    signal backRequested()
    spacing: 8
    Component.onCompleted: bluetooth.startDiscovery()
    Component.onDestruction: bluetooth.stopDiscovery()
    RowLayout {
        Layout.fillWidth: true
        Button { text: qsTr("Back"); onClicked: bluetoothPage.backRequested() }
        Label { text: qsTr("Bluetooth"); font.bold: true; Layout.fillWidth: true }
        BusyIndicator { running: bluetoothPage.bluetooth.discovering; implicitWidth: 24; implicitHeight: 24 }
    }
    Label {
        visible: !bluetoothPage.bluetooth.powered
        text: qsTr("Bluetooth is off.")
    }
    ListView {
        objectName: "bluetoothDevices"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: bluetoothPage.bluetooth.powered ? bluetoothPage.bluetooth.devices : []
        delegate: ItemDelegate {
            id: deviceRow
            required property var modelData
            width: ListView.view.width
            icon.name: modelData.icon
            // Second line: what is happening with the device, or why the
            // last attempt failed.
            readonly property string status: modelData.state === "pairing" ? qsTr("Pairing\u2026")
                : modelData.state === "connecting" ? qsTr("Connecting\u2026")
                : modelData.error ? qsTr("Failed: %1").arg(modelData.error)
                : modelData.connected ? qsTr("Connected")
                : modelData.paired ? qsTr("Paired")
                : ""
            text: modelData.name + (status !== "" ? "\n" + status : "")
            onClicked: {
                if (modelData.connected) bluetoothPage.bluetooth.disconnectDevice(modelData.address)
                else if (modelData.paired) bluetoothPage.bluetooth.connectDevice(modelData.address)
                else bluetoothPage.bluetooth.pair(modelData.address)
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: if (deviceRow.modelData.paired) forgetMenu.popup()
            }
            onPressAndHold: if (modelData.paired) forgetMenu.popup()
            Menu {
                id: forgetMenu
                MenuItem {
                    text: qsTr("Forget")
                    onTriggered: bluetoothPage.bluetooth.forget(deviceRow.modelData.address)
                }
            }
        }
    }
    ColumnLayout {
        id: pairingBox
        objectName: "pairingRequest"
        readonly property var request: bluetoothPage.bluetooth.pairingRequest
        visible: request.address !== undefined
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: pairingBox.request.kind === "confirm"
                ? qsTr("Pair with %1? Check that it shows %2.").arg(pairingBox.request.name).arg(pairingBox.request.passkey)
                : pairingBox.request.kind === "display"
                ? qsTr("Enter %2 on %1.").arg(pairingBox.request.name).arg(pairingBox.request.passkey)
                : qsTr("Allow %1 to pair?").arg(pairingBox.request.name)
        }
        RowLayout {
            Button { text: qsTr("Cancel"); onClicked: bluetoothPage.bluetooth.replyPairing(false) }
            Button {
                visible: pairingBox.request.kind !== "display"
                text: qsTr("Pair")
                onClicked: bluetoothPage.bluetooth.replyPairing(true)
            }
        }
    }
}
