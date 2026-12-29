// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A level slider with a small hamburger button on its right. The button
// opens the device list; the slider controls the selected device
// (docs/design/ControlPanel.md D4). Used for brightness and volume.
ColumnLayout {
    id: deviceSlider
    required property string title
    // Entries are maps; labelKey/idKey name the fields to show and select by.
    required property var devices
    required property string labelKey
    required property string idKey
    required property string selected
    // 0.0-1.0, or negative while unknown.
    required property real level
    // Lowest level the slider offers.
    property real minimum: 0
    signal selectRequested(string id)
    signal levelRequested(real value)
    Layout.fillWidth: true
    spacing: 4
    Label { text: deviceSlider.title }
    RowLayout {
        Layout.fillWidth: true
        Slider {
            id: slider
            objectName: "levelSlider"
            // Fill against the groove (midlight): the main colour in the
            // light scheme, its light shade in the dark one, where the main
            // colour itself is too close to the dark groove.
            palette.dark: Theme.dark ? Theme.accentText : Theme.accent
            Layout.fillWidth: true
            from: deviceSlider.minimum
            to: 1
            stepSize: 0.01
            enabled: deviceSlider.level >= 0
            onMoved: deviceSlider.levelRequested(value)
            // Daemon updates must not fight the finger while dragging.
            // RestoreNone: with the default mode, releasing the binding on
            // press puts back the value from before the binding (the
            // Slider's initial 0), so a touch made the slider jump to 0.
            Binding on value {
                when: !slider.pressed
                value: Math.max(deviceSlider.minimum, deviceSlider.level)
                restoreMode: Binding.RestoreNone
            }
        }
        ShellToolButton {
            filled: true
            objectName: "deviceMenuButton"
            text: "\u2630"
            enabled: deviceSlider.devices.length > 0
            onClicked: deviceMenu.open()
            ShellMenu {
                id: deviceMenu
                objectName: "deviceMenu"
                y: parent.height
                Repeater {
                    model: deviceSlider.devices
                    delegate: ShellMenuItem {
                        required property var modelData
                        text: modelData[deviceSlider.labelKey]
                        checkable: true
                        checked: modelData[deviceSlider.idKey] === deviceSlider.selected
                        // Choosing the current device again would uncheck it;
                        // the check mark always follows the selection.
                        onTriggered: {
                            deviceSlider.selectRequested(modelData[deviceSlider.idKey])
                            checked = Qt.binding(() => modelData[deviceSlider.idKey] === deviceSlider.selected)
                        }
                    }
                }
            }
        }
    }
}
