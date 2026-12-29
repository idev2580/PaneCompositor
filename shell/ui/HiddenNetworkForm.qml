// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Joins a Wi-Fi network that does not broadcast its name: SSID, security
// and password are typed in (docs/design/ControlPanel.md D47).
ColumnLayout {
    id: form
    required property var network
    signal closeRequested()
    // The daemon refused the last attempt (e.g. no Wi-Fi device).
    property bool failed: false
    // UTF-8 length; a lone surrogate counts as the 3 bytes of U+FFFD.
    function utf8Length(value) {
        let bytes = 0
        for (let i = 0; i < value.length; ++i) {
            const c = value.charCodeAt(i)
            if (c < 0x80) bytes += 1
            else if (c < 0x800) bytes += 2
            else if (c >= 0xD800 && c < 0xDC00 && i + 1 < value.length
                     && value.charCodeAt(i + 1) >= 0xDC00 && value.charCodeAt(i + 1) < 0xE000) {
                bytes += 4
                ++i
            } else bytes += 3
        }
        return bytes
    }
    // Leaves nothing from an earlier attempt behind.
    function reset() {
        ssidField.text = ""
        secretField.text = ""
        failed = false
    }
    Layout.fillWidth: true
    Label { text: qsTr("Hidden Network"); font.bold: true }
    TextField {
        background: ShellFieldBackground {}
        id: ssidField
        // Selection on the main colour: the palette's highlight is the focus
        // ring colour (PanelWindow.qml).
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        objectName: "hiddenSsid"
        Layout.fillWidth: true
        placeholderText: qsTr("Network name (SSID)")
        // SSIDs are at most 32 bytes (IEEE 802.11), counted in UTF-8.
        readonly property int byteLength: form.utf8Length(text)
        onTextChanged: form.failed = false
    }
    ShellComboBox {
        id: securityBox
        objectName: "hiddenSecurity"
        Layout.fillWidth: true
        textRole: "text"
        valueRole: "value"
        onActivated: form.failed = false
        model: [
            {value: "psk", text: qsTr("WPA/WPA2 Personal")},
            {value: "sae", text: qsTr("WPA3 Personal")},
            {value: "wep", text: qsTr("WEP")},
            {value: "none", text: qsTr("None")}
        ]
    }
    TextField {
        background: ShellFieldBackground {}
        id: secretField
        // Selection on the main colour: the palette's highlight is the focus
        // ring colour (PanelWindow.qml).
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        objectName: "hiddenPassword"
        Layout.fillWidth: true
        visible: securityBox.currentValue !== "none"
        echoMode: TextInput.Password
        placeholderText: qsTr("Password")
        onTextChanged: form.failed = false
        // Same rules as for a visible network (WifiPage.qml, D36).
        validator: RegularExpressionValidator {
            regularExpression: securityBox.currentValue === "psk" ? /.{8,63}|[0-9a-fA-F]{64}/
                : securityBox.currentValue === "wep" ? /.{1,64}/ : /.+/
        }
    }
    Label {
        objectName: "hiddenError"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.error
        visible: text !== ""
        text: ssidField.byteLength > 32 ? qsTr("The network name is too long (at most 32 bytes).")
            : form.failed ? qsTr("Could not connect: Wi-Fi is not available.") : ""
    }
    RowLayout {
        ShellButton {
            objectName: "hiddenCancel"
            icon.source: "qrc:/pane/icons/cancel.svg"
            text: qsTr("Cancel")
            onClicked: {
                form.reset()
                form.closeRequested()
            }
        }
        ShellButton {
            objectName: "hiddenConnect"
            icon.source: "qrc:/pane/icons/link.svg"
            text: qsTr("Connect")
            enabled: form.network.enabled && ssidField.text.length > 0 && ssidField.byteLength <= 32
                && (securityBox.currentValue === "none" || secretField.acceptableInput)
            onClicked: {
                // Kept open with what was typed when the daemon refuses.
                if (!form.network.connectHidden(ssidField.text, securityBox.currentValue,
                        securityBox.currentValue === "none" ? "" : secretField.text)) {
                    form.failed = true
                    return
                }
                form.reset()
                form.closeRequested()
            }
        }
    }
}
