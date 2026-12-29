// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Wi-Fi page password box for ssid: a new network's, or one NetworkManager asked for.
ColumnLayout {
    id: box
    objectName: "wifiPassword"
    // The WifiPage this box belongs to.
    required property var page
    property string ssid
    spacing: 4
    // A box that appears, or that now asks for another network, starts
    // empty, hidden and with the focus.
    function reset() {
        if (!visible) return
        passwordField.text = ""
        reveal.checked = false
        // After the layout has placed the field.
        Qt.callLater(() => passwordField.forceActiveFocus())
    }
    Component.onCompleted: reset()
    onVisibleChanged: reset()
    onSsidChanged: reset()
    Label { text: qsTr("Password for %1").arg(box.ssid) }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            background: ShellFieldBackground {}
            selectionColor: Theme.accent
            selectedTextColor: Theme.textOnAccent
            id: passwordField
            objectName: "wifiPasswordField"
            Layout.fillWidth: true
            echoMode: reveal.checked ? TextInput.Normal : TextInput.Password
            // A new network's password follows the rules NetworkManager
            // checks: WPA-PSK 8 to 63 characters or 64 hex digits, WPA3
            // (SAE) any length, WEP a key or a passphrase of up to 64
            // characters. A password NetworkManager asks for itself may be
            // any secret (802.1X too), so it is not checked.
            validator: RegularExpressionValidator {
                regularExpression: box.page.requestedSsid !== "" || box.page.pendingKind === "sae" ? /.+/
                    : box.page.pendingKind === "wep" ? /.{1,64}/
                    : /.{8,63}|[0-9a-fA-F]{64}/
            }
            onAccepted: if (connectButton.enabled) connectButton.clicked()
        }
        ShellToolButton {
            filled: true
            id: reveal
            objectName: "wifiPasswordReveal"
            checkable: true
            icon.source: checked ? "qrc:/pane/icons/visibility_off.svg" : "qrc:/pane/icons/visibility.svg"
            display: AbstractButton.IconOnly
            text: checked ? qsTr("Hide password") : qsTr("Show password")
            ShellToolTip {}
        }
    }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        ShellButton {
            objectName: "wifiPasswordCancel"
            icon.source: "qrc:/pane/icons/cancel.svg"
            text: qsTr("Cancel")
            onClicked: {
                if (box.page.requestedSsid !== "") box.page.network.cancelPasswordRequest()
                else box.page.pendingSsid = ""
            }
        }
        ShellButton {
            id: connectButton
            objectName: "wifiConnectButton"
            icon.source: "qrc:/pane/icons/link.svg"
            text: qsTr("Connect")
            enabled: passwordField.acceptableInput
            onClicked: {
                if (box.page.requestedSsid !== "") {
                    box.page.network.providePassword(passwordField.text)
                } else {
                    box.page.network.connectTo(box.page.pendingSsid, passwordField.text)
                    box.page.pendingSsid = ""
                }
                passwordField.text = ""
            }
        }
    }
}
