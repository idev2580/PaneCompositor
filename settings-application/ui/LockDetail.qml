// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Lock screen settings (docs/design/LockScreen.md 7): the PIN and "lock
// when the screen turns off" with its delay. The automatic screen-off time
// is on the Power page (answer 7).
Kirigami.ScrollablePage {
    id: root

    required property var lockClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Lock Screen")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Sign-in")
        }
        Label {
            objectName: "pinStatus"
            Kirigami.FormData.label: qsTr("PIN:")
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 24
            wrapMode: Text.Wrap
            // Nothing is known while the daemon is not there.
            text: !root.lockClient.available ? qsTr("Unknown")
                : root.lockClient.pinSet
                ? qsTr("Set. The lock screen asks for the PIN first; the password still works.")
                : qsTr("Not set. The lock screen asks for the account password.")
        }
        RowLayout {
            spacing: Kirigami.Units.smallSpacing
            ShellButton {
                objectName: "setPinButton"
                visible: !root.lockClient.pinSet
                enabled: root.lockClient.available && !root.lockClient.busy
                text: qsTr("Set PIN")
                // Theme icon first (tinted for dark and light themes); the
                // bundled file when the theme has none.
                icon.name: "list-add"
                icon.source: Qt.resolvedUrl("icons/pin-set.svg")
                onClicked: pinDialog.openFor("set")
            }
            ShellButton {
                objectName: "changePinButton"
                visible: root.lockClient.pinSet
                enabled: root.lockClient.available && !root.lockClient.busy
                text: qsTr("Change PIN")
                icon.name: "document-edit"
                icon.source: Qt.resolvedUrl("icons/pin-change.svg")
                onClicked: pinDialog.openFor("change")
            }
            ShellButton {
                objectName: "removePinButton"
                visible: root.lockClient.pinSet
                enabled: root.lockClient.available && !root.lockClient.busy
                text: qsTr("Remove PIN")
                icon.source: Qt.resolvedUrl("icons/pin-remove.svg")
                icon.color: "transparent"
                onClicked: pinDialog.openFor("remove")
            }
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Automatic Lock")
        }
        SettingsSwitch {
            objectName: "lockAfterScreenOffSwitch"
            Kirigami.FormData.label: qsTr("Lock when the screen turns off:")
            enabled: root.lockClient.available
            checked: root.lockClient.lockAfterScreenOff
            onToggled: {
                root.lockClient.setLockAfterScreenOff(checked)
                // Show what is stored, also when the call failed (toggling
                // broke the binding).
                checked = Qt.binding(() => root.lockClient.lockAfterScreenOff)
            }
        }
        SettingsSpinBox {
            id: delaySpin
            objectName: "lockDelaySpin"
            Kirigami.FormData.label: qsTr("Seconds after the screen turns off:")
            enabled: root.lockClient.available && root.lockClient.lockAfterScreenOff
            from: 0
            to: 3600
            editable: true
            value: root.lockClient.lockDelay
            // valueModified comes on each step and when a typed number is
            // accepted (Enter or focus out). Applied after a short pause, so
            // holding an arrow does not save the file at every step.
            onValueModified: applyTimer.restart()
            Timer {
                id: applyTimer
                interval: 400
                onTriggered: delaySpin.apply()
            }
            function apply() {
                if (value !== root.lockClient.lockDelay) root.lockClient.setLockDelay(value)
                value = Qt.binding(() => root.lockClient.lockDelay)
            }
        }
        Label {
            Layout.fillWidth: true
            // FormLayout gives a field its implicit width; cap it so the
            // text wraps instead of running out of the window.
            Layout.maximumWidth: Kirigami.Units.gridUnit * 24
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("0 locks as soon as the screen turns off. If the screen comes back on before then, it does not lock. The screen also locks before the computer sleeps, and with the lock shortcut (Win+L by default).")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.lockClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }

    // Asks for the account password (always) and the new PIN twice (set,
    // change). The daemon checks the password (answer 3).
    Dialog {
        background: ShellSurface {}
        id: pinDialog
        objectName: "pinDialog"
        property string action: "set"
        property string error: ""
        readonly property bool needsPin: action !== "remove"
        readonly property bool pinValid: /^[0-9]{4,32}$/.test(newPin.text)
        readonly property bool ready: password.text.length > 0
            && (!needsPin || (pinValid && newPin.text === confirmPin.text))

        function openFor(what) {
            action = what
            error = ""
            password.text = ""
            newPin.text = ""
            confirmPin.text = ""
            open()
            password.forceActiveFocus()
        }
        function submit() {
            if (!ready || root.lockClient.busy) return
            error = ""
            if (action === "remove") root.lockClient.removePin(password.text)
            else root.lockClient.setPin(password.text, newPin.text)
        }

        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 18)
        modal: true
        closePolicy: root.lockClient.busy ? Popup.NoAutoClose : Popup.CloseOnEscape
        title: action === "set" ? qsTr("Set PIN")
             : action === "change" ? qsTr("Change PIN") : qsTr("Remove PIN")

        Connections {
            target: root.lockClient
            function onPinChangeFinished(message) {
                if (!pinDialog.opened) return
                if (message.length === 0) {
                    password.text = ""
                    newPin.text = ""
                    confirmPin.text = ""
                    pinDialog.close()
                } else {
                    pinDialog.error = message
                    password.text = ""
                    password.forceActiveFocus()
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Label { text: qsTr("Account password") }
            TextField {
                background: ShellFieldBackground {}
                id: password
                objectName: "pinDialogPassword"
                Layout.preferredWidth: Kirigami.Units.gridUnit * 16
                echoMode: TextInput.Password
                enabled: !root.lockClient.busy
                onAccepted: pinDialog.needsPin ? newPin.forceActiveFocus() : pinDialog.submit()
            }
            Label { visible: pinDialog.needsPin; text: qsTr("New PIN (4 digits or more)") }
            TextField {
                background: ShellFieldBackground {}
                id: newPin
                objectName: "pinDialogPin"
                visible: pinDialog.needsPin
                Layout.fillWidth: true
                echoMode: TextInput.Password
                enabled: !root.lockClient.busy
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhSensitiveData
                validator: RegularExpressionValidator { regularExpression: /[0-9]{0,32}/ }
                onAccepted: confirmPin.forceActiveFocus()
            }
            Label { visible: pinDialog.needsPin; text: qsTr("Confirm the new PIN") }
            TextField {
                background: ShellFieldBackground {}
                id: confirmPin
                objectName: "pinDialogConfirm"
                visible: pinDialog.needsPin
                Layout.fillWidth: true
                echoMode: TextInput.Password
                enabled: !root.lockClient.busy
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhSensitiveData
                validator: RegularExpressionValidator { regularExpression: /[0-9]{0,32}/ }
                onAccepted: pinDialog.submit()
            }
            Label {
                objectName: "pinDialogMessage"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: root.lockClient.busy ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
                text: root.lockClient.busy ? qsTr("Checking the password…")
                    : pinDialog.error.length > 0 ? pinDialog.error
                    : pinDialog.needsPin && newPin.text.length > 0 && !pinDialog.pinValid
                        ? qsTr("The PIN must be 4 to 32 digits.")
                    : pinDialog.needsPin && confirmPin.text.length > 0 && newPin.text !== confirmPin.text
                        ? qsTr("The two PINs differ.")
                    : ""
            }
        }

        footer: DialogButtonBox {
            background: null
            ShellButton {
                objectName: "pinDialogCancel"
                text: qsTr("Cancel")
                enabled: !root.lockClient.busy
                icon.name: "dialog-cancel"
                icon.source: Qt.resolvedUrl("icons/dialog-cancel.svg")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            ShellButton {
                objectName: "pinDialogOk"
                text: pinDialog.action === "remove" ? qsTr("Remove") : qsTr("Save")
                enabled: pinDialog.ready && !root.lockClient.busy
                icon.source: pinDialog.action === "remove"
                    ? Qt.resolvedUrl("icons/pin-remove.svg") : Qt.resolvedUrl("icons/dialog-ok.svg")
                icon.color: "transparent"
                onClicked: pinDialog.submit()
            }
            onRejected: pinDialog.close()
        }
    }
}
