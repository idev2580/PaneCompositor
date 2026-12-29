// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Global input policy: touchpad, Wayland input method, and physical keyboard
// key remapping. Every change applies immediately through the daemon.
Kirigami.ScrollablePage {
    id: root

    required property var inputClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    readonly property var sourceKeyOptions: [
        { "id": "RALT", "name": qsTr("Right Alt (RALT)") },
        { "id": "RCTL", "name": qsTr("Right Ctrl (RCTL)") },
        { "id": "CAPS", "name": qsTr("Caps Lock (CAPS)") },
        { "id": "LALT", "name": qsTr("Left Alt (LALT)") },
        { "id": "LCTL", "name": qsTr("Left Ctrl (LCTL)") },
        { "id": "LWIN", "name": qsTr("Left Super (LWIN)") },
        { "id": "RWIN", "name": qsTr("Right Super (RWIN)") },
        { "id": "MENU", "name": qsTr("Menu (MENU)") },
        { "id": "ESC", "name": qsTr("Escape (ESC)") },
        { "id": "TAB", "name": qsTr("Tab (TAB)") },
        { "id": "INS", "name": qsTr("Insert (INS)") },
        { "id": "DELE", "name": qsTr("Delete (DELE)") },
        { "id": "TLDE", "name": qsTr("Grave / ~ (TLDE)") },
        { "id": "BKSL", "name": qsTr("Backslash (BKSL)") }
    ]

    readonly property var targetKeyOptions: [
        { "id": "Hangul", "name": qsTr("Hangul (한/영)") },
        { "id": "Hangul_Hanja", "name": qsTr("Hanja (한자)") },
        { "id": "Escape", "name": qsTr("Escape") },
        { "id": "Control_L", "name": qsTr("Left Ctrl") },
        { "id": "Control_R", "name": qsTr("Right Ctrl") },
        { "id": "Alt_L", "name": qsTr("Left Alt") },
        { "id": "Alt_R", "name": qsTr("Right Alt") },
        { "id": "Shift_L", "name": qsTr("Left Shift") },
        { "id": "Shift_R", "name": qsTr("Right Shift") },
        { "id": "Caps_Lock", "name": qsTr("Caps Lock") },
        { "id": "Super_L", "name": qsTr("Left Super") },
        { "id": "Super_R", "name": qsTr("Right Super") },
        { "id": "BackSpace", "name": qsTr("Backspace") },
        { "id": "Delete", "name": qsTr("Delete") },
        { "id": "Return", "name": qsTr("Enter") },
        { "id": "Tab", "name": qsTr("Tab") },
        { "id": "space", "name": qsTr("Space") },
        { "id": "XF86AudioRaiseVolume", "name": qsTr("Volume Up") },
        { "id": "XF86AudioLowerVolume", "name": qsTr("Volume Down") },
        { "id": "XF86AudioMute", "name": qsTr("Volume Mute") },
        { "id": "XF86MonBrightnessUp", "name": qsTr("Brightness Up") },
        { "id": "XF86MonBrightnessDown", "name": qsTr("Brightness Down") },
        { "id": "NoSymbol", "name": qsTr("Disabled") }
    ]

    readonly property var remapList: {
        const map = root.inputClient.keyRemaps || ({})
        const keys = Object.keys(map).sort()
        const result = []
        for (let i = 0; i < keys.length; ++i) {
            result.push({ "from": keys[i], "to": String(map[keys[i]]) })
        }
        return result
    }

    function labelForSource(id) {
        for (let i = 0; i < sourceKeyOptions.length; ++i) {
            if (sourceKeyOptions[i].id === id)
                return sourceKeyOptions[i].name
        }
        return id
    }

    function labelForTarget(id) {
        for (let i = 0; i < targetKeyOptions.length; ++i) {
            if (targetKeyOptions[i].id === id)
                return targetKeyOptions[i].name
        }
        return id
    }

    signal backClicked

    title: qsTr("Inputs")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Touchpad")
        }
        SettingsSwitch {
            objectName: "tapToClickSwitch"
            Kirigami.FormData.label: qsTr("Tap to click:")
            enabled: root.inputClient.available
            checked: root.inputClient.tapToClick
            onClicked: root.inputClient.setTapToClick(checked)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("One-finger tap clicks left, two-finger tap clicks right.")
        }
        SettingsSwitch {
            objectName: "touchpadNaturalScrollSwitch"
            Kirigami.FormData.label: qsTr("Reverse scrolling:")
            enabled: root.inputClient.available
            checked: root.inputClient.touchpadNaturalScroll
            onClicked: root.inputClient.setTouchpadNaturalScroll(checked)
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Mouse")
        }
        SettingsSwitch {
            objectName: "mouseNaturalScrollSwitch"
            Kirigami.FormData.label: qsTr("Reverse scrolling:")
            enabled: root.inputClient.available
            checked: root.inputClient.mouseNaturalScroll
            onClicked: root.inputClient.setMouseNaturalScroll(checked)
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Virtual Keyboard")
        }
        ShellComboBox {
            objectName: "virtualKeyboardCombo"
            Kirigami.FormData.label: qsTr("Input method:")
            enabled: root.inputClient.available
            textRole: "name"
            valueRole: "id"
            model: [{ "id": "", "name": qsTr("None") }].concat(root.inputClient.virtualKeyboards || [])
            currentValue: root.inputClient.virtualKeyboard || ""
            onActivated: root.inputClient.setVirtualKeyboard(currentValue)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("Select an installed Wayland input method (such as Fcitx 5 or IBus Wayland). The compositor starts and connects it automatically.")
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Key Remapping")
        }
        ShellComboBox {
            id: remapFromCombo
            objectName: "remapFromCombo"
            Kirigami.FormData.label: qsTr("Physical key:")
            enabled: root.inputClient.available
            textRole: "name"
            valueRole: "id"
            model: root.sourceKeyOptions
        }
        RowLayout {
            Kirigami.FormData.label: qsTr("Remap to:")
            spacing: Kirigami.Units.smallSpacing
            ShellComboBox {
                id: remapToCombo
                objectName: "remapToCombo"
                enabled: root.inputClient.available
                textRole: "name"
                valueRole: "id"
                model: root.targetKeyOptions
            }
            ShellButton {
                objectName: "addKeyRemapButton"
                enabled: root.inputClient.available
                icon.source: "qrc:/pane/icons/add.svg"
                text: qsTr("Add")
                onClicked: root.inputClient.addKeyRemap(
                    String(remapFromCombo.currentValue),
                    String(remapToCombo.currentValue))
            }
        }
        ColumnLayout {
            Kirigami.FormData.label: qsTr("Active remappings:")
            visible: root.remapList.length > 0
            spacing: Kirigami.Units.smallSpacing
            Repeater {
                model: root.remapList
                delegate: RowLayout {
                    required property var modelData
                    spacing: Kirigami.Units.smallSpacing
                    Label {
                        text: root.labelForSource(modelData.from) + " → " +
                              root.labelForTarget(modelData.to)
                    }
                    ShellToolButton {
                        objectName: "removeKeyRemap-" + modelData.from
                        enabled: root.inputClient.available
                        icon.source: "qrc:/pane/icons/delete.svg"
                        display: AbstractButton.IconOnly
                        SettingsHint {}
                        text: qsTr("Remove remapping")
                        onClicked: root.inputClient.removeKeyRemap(modelData.from)
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("Remap physical keyboard keys (for example, Right Alt to Hangul). Changes apply immediately.")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.inputClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }
}
