// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Power button and laptop lid actions (one page for both). Every change
// applies immediately through the daemon to the compositor.
// "System default" leaves the event to systemd-logind (logind.conf).
Kirigami.ScrollablePage {
    id: root

    property var powerProfiles: null
    required property var powerClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Power")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    // ComboBox.currentValue is read-only: select by index, at start and
    // whenever the daemon reports a change.
    Connections {
        target: root.powerClient

        function onPowerButtonActionChanged() {
            buttonCombo.select(root.powerClient.powerButtonAction)
        }
        function onLidCloseActionChanged() {
            lidCombo.select(root.powerClient.lidCloseAction)
        }
        function onScreenOffTimeoutChanged() {
            timeoutCombo.select(root.powerClient.screenOffTimeout)
        }
        function onAutoSuspendTimeoutChanged() {
            suspendCombo.select(root.powerClient.autoSuspendTimeout)
        }
    }

    Kirigami.FormLayout {
        ShellComboBox {
            objectName: "powerProfileCombo"
            Kirigami.FormData.label: qsTr("Power profile:")
            property var profiles: root.powerProfiles
            model: profiles?.labels ?? []
            enabled: count > 0 && !profiles.busy
            currentIndex: profiles?.current ?? -1
            displayText: count ? currentText : qsTr("Unavailable")
            onActivated: index => profiles.select(index)
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Buttons and Lid")
        }
        ShellComboBox {
            id: buttonCombo

            function select(value) {
                currentIndex = indexOfValue(value)
            }

            objectName: "powerButtonCombo"
            Kirigami.FormData.label: qsTr("When the power button is pressed:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "system", text: qsTr("System default") },
                { value: "screen_off", text: qsTr("Turn screens off, press again to turn on") }
            ]
            Component.onCompleted: select(root.powerClient.powerButtonAction)
            // A refused change shows the value actually in effect again.
            onActivated: {
                if (!root.powerClient.setPowerButtonAction(currentValue))
                    select(root.powerClient.powerButtonAction)
            }
        }
        ShellComboBox {
            id: lidCombo

            function select(value) {
                currentIndex = indexOfValue(value)
            }

            objectName: "lidCloseCombo"
            Kirigami.FormData.label: qsTr("When the laptop lid is closed:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "system", text: qsTr("System default") },
                { value: "screen_off", text: qsTr("Turn the built-in screen off") },
                { value: "ignore", text: qsTr("Do nothing") }
            ]
            Component.onCompleted: select(root.powerClient.lidCloseAction)
            onActivated: {
                if (!root.powerClient.setLidCloseAction(currentValue))
                    select(root.powerClient.lidCloseAction)
            }
        }
        ShellComboBox {
            id: timeoutCombo

            function select(value) {
                currentIndex = indexOfValue(value)
            }

            objectName: "screenOffTimeoutCombo"
            Kirigami.FormData.label: qsTr("Turn screens off after no input for:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: 0, text: qsTr("Never") },
                { value: 60, text: qsTr("1 minute") },
                { value: 120, text: qsTr("2 minutes") },
                { value: 300, text: qsTr("5 minutes") },
                { value: 600, text: qsTr("10 minutes") },
                { value: 900, text: qsTr("15 minutes") },
                { value: 1800, text: qsTr("30 minutes") }
            ]
            Component.onCompleted: select(root.powerClient.screenOffTimeout)
            onActivated: {
                if (!root.powerClient.setScreenOffTimeout(currentValue))
                    select(root.powerClient.screenOffTimeout)
            }
        }
        ShellComboBox {
            id: suspendCombo

            function select(value) {
                currentIndex = indexOfValue(value)
            }

            objectName: "autoSuspendTimeoutCombo"
            Kirigami.FormData.label: qsTr("Suspend after screen turns off for:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: 0, text: qsTr("Never") },
                { value: 60, text: qsTr("1 minute") },
                { value: 120, text: qsTr("2 minutes") },
                { value: 300, text: qsTr("5 minutes") },
                { value: 600, text: qsTr("10 minutes") },
                { value: 900, text: qsTr("15 minutes") },
                { value: 1800, text: qsTr("30 minutes") },
                { value: 3600, text: qsTr("60 minutes") }
            ]
            Component.onCompleted: select(root.powerClient.autoSuspendTimeout)
            onActivated: {
                if (!root.powerClient.setAutoSuspendTimeout(currentValue))
                    select(root.powerClient.autoSuspendTimeout)
            }
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Battery")
        }
        SettingsSwitch {
            objectName: "showBatteryPercentageSwitch"
            Kirigami.FormData.label: qsTr("Show battery percentage in top bar:")
            enabled: root.powerClient.available
            checked: root.powerClient.showBatteryPercentage
            onClicked: {
                if (!root.powerClient.setShowBatteryPercentage(checked))
                    checked = Qt.binding(function () { return root.powerClient.showBatteryPercentage })
            }
        }
        Label {
            // FormLayout sizes its column from implicit widths: an
            // unbounded wrapping label grows past the page and is cut off.
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 20
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("System default leaves the event to systemd-logind (usually power off for the button and suspend for the lid). Opening the lid turns the screen back on. Screens turned off by the power button or after no input come back on with any touch, mouse or key input.")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.powerClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }
}
