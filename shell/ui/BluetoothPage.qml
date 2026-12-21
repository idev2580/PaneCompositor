// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
        ToolButton {
            objectName: "bluetoothBackButton"
            icon.source: "qrc:/pane/icons/arrow_back.svg"
            display: AbstractButton.IconOnly
            text: qsTr("Back")
            ToolTip.visible: hovered
            ToolTip.text: text
            onClicked: bluetoothPage.backRequested()
        }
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
            // The application's own icon: the session may have no icon theme.
            icon.source: "qrc:/pane/icons/bluetooth.svg"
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
                    icon.source: "qrc:/pane/icons/delete.svg"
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
        // A new request starts with an empty field that has the focus.
        Component.onCompleted: if (request.kind === "pin" || request.kind === "passkey")
            Qt.callLater(() => pairingCode.forceActiveFocus())
        onRequestChanged: {
            pairingCode.text = ""
            // After the field's visible binding has caught up.
            if (request.kind === "pin" || request.kind === "passkey")
                Qt.callLater(() => pairingCode.forceActiveFocus())
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: pairingBox.request.kind === "confirm"
                ? qsTr("Pair with %1? Check that it shows %2.").arg(pairingBox.request.name).arg(pairingBox.request.passkey)
                : pairingBox.request.kind === "display"
                ? qsTr("Type %2 on %1, then press Enter.").arg(pairingBox.request.name).arg(pairingBox.request.passkey)
                : pairingBox.request.kind === "pin"
                ? qsTr("Enter the PIN code of %1.").arg(pairingBox.request.name)
                : pairingBox.request.kind === "passkey"
                ? qsTr("Enter the passkey shown on %1.").arg(pairingBox.request.name)
                : pairingBox.request.kind === "service"
                ? qsTr("Allow %1 to connect?").arg(pairingBox.request.name)
                : qsTr("Pair with %1?").arg(pairingBox.request.name)
        }
        TextField {
            id: pairingCode
            // Selection on the main colour: the palette's highlight is the focus
            // ring colour (PanelWindow.qml).
            selectionColor: Theme.accent
            selectedTextColor: Theme.textOnAccent
            objectName: "pairingCode"
            readonly property bool wanted: pairingBox.request.kind === "pin"
                || pairingBox.request.kind === "passkey"
            visible: wanted
            Layout.fillWidth: true
            inputMethodHints: pairingBox.request.kind === "passkey" ? Qt.ImhDigitsOnly : Qt.ImhNone
            validator: RegularExpressionValidator {
                regularExpression: pairingBox.request.kind === "passkey" ? /[0-9]{1,6}/ : /[A-Za-z0-9]{1,16}/
            }
            onAccepted: pairButton.clicked()
        }
        RowLayout {
            Button {
                objectName: "pairingCancel"
                icon.source: "qrc:/pane/icons/cancel.svg"
                text: qsTr("Cancel")
                onClicked: bluetoothPage.bluetooth.replyPairing(false)
            }
            Button {
                id: pairButton
                objectName: "pairButton"
                visible: pairingBox.request.kind !== "display"
                enabled: !pairingCode.wanted || pairingCode.acceptableInput
                icon.source: "qrc:/pane/icons/check.svg"
                text: pairingBox.request.kind === "service" ? qsTr("Allow") : qsTr("Pair")
                onClicked: {
                    if (pairingCode.wanted) bluetoothPage.bluetooth.providePairingCode(pairingCode.text)
                    else bluetoothPage.bluetooth.replyPairing(true)
                }
            }
        }
    }
}
