// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "KeyLayout.js" as KeyLayout

// Full-width bottom-edge on-screen keyboard. Emits standard Linux evdev
// keycodes over zwp_virtual_keyboard_v1 so the active input method (Fcitx 5)
// handles character composition while Pane handles modifiers and Fn keys.
Window {
    id: oskWindow

    required property var keyboard
    required property var controller

    title: qsTr("Pane On-Screen Keyboard")
    flags: Qt.FramelessWindowHint
    visible: false
    width: Screen.width
    height: 280
    color: Theme.background

    property bool shiftActive: false
    property bool ctrlActive: false
    property bool altActive: false
    property bool metaActive: false
    property bool fnActive: false

    Binding {
        target: Theme
        property: "dark"
        value: oskWindow.controller.colorScheme !== "light"
    }
    Binding {
        target: Theme
        property: "mainColor"
        value: oskWindow.controller.mainColor === "blue" ? "blue" : "purple"
    }

    function send(code) {
        oskWindow.keyboard.sendKey(code, oskWindow.shiftActive,
            oskWindow.ctrlActive, oskWindow.altActive, oskWindow.metaActive)
        oskWindow.shiftActive = false
        oskWindow.ctrlActive = false
        oskWindow.altActive = false
        oskWindow.metaActive = false
    }

    // Row 1: normal number row switches to Esc + F1..F12 when Fn is active.
    readonly property var row1Normal: KeyLayout.row1Normal
    readonly property var row1Fn: [
        { label: "Esc", code: 1 },
        { label: "F1", code: 59 },
        { label: "F2", code: 60 },
        { label: "F3", code: 61 },
        { label: "F4", code: 62 },
        { label: "F5", code: 63 },
        { label: "F6", code: 64 },
        { label: "F7", code: 65 },
        { label: "F8", code: 66 },
        { label: "F9", code: 67 },
        { label: "F10", code: 68 },
        { label: "F11", code: 87 },
        { label: "F12", code: 88 }
    ]
    readonly property var row2Keys: KeyLayout.row2Keys
    readonly property var row3Keys: KeyLayout.row3Keys
    readonly property var row4Keys: KeyLayout.row4Keys

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: Theme.border
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        // Row 1: ` / 1..0 / - / = (or Esc / F1..F12 when Fn active) + Backspace
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            Repeater {
                model: oskWindow.fnActive ? oskWindow.row1Fn : oskWindow.row1Normal
                delegate: KeyButton {
                    required property var modelData
                    objectName: "code" + modelData.code
                    label: oskWindow.fnActive
                        ? modelData.label
                        : (oskWindow.shiftActive ? modelData.shifted : modelData.label)
                    secondaryLabel: modelData.shifted ?? ""
                    accented: oskWindow.fnActive
                    onTriggered: oskWindow.send(modelData.code)
                }
            }
            KeyButton {
                objectName: "keyBackspace"
                label: "⌫"
                weight: 1.6
                accented: true
                repeatable: true
                onTriggered: oskWindow.send(14)
            }
        }

        // Row 2: Tab + QWERTYUIOP[]\
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            KeyButton {
                objectName: "keyTab"
                label: "Tab"
                weight: 1.4
                accented: true
                onTriggered: oskWindow.send(15)
            }
            Repeater {
                model: oskWindow.row2Keys
                delegate: KeyButton {
                    required property var modelData
                    objectName: "code" + modelData.code
                    label: oskWindow.shiftActive ? modelData.shifted : modelData.label
                    onTriggered: oskWindow.send(modelData.code)
                }
            }
        }

        // Row 3: Shift + ASDFGHJKL;' + Enter
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            KeyButton {
                objectName: "keyLeftShift"
                label: "Shift"
                weight: 1.7
                accented: true
                active: oskWindow.shiftActive
                onTriggered: oskWindow.shiftActive = !oskWindow.shiftActive
            }
            Repeater {
                model: oskWindow.row3Keys
                delegate: KeyButton {
                    required property var modelData
                    objectName: "code" + modelData.code
                    label: oskWindow.shiftActive ? modelData.shifted : modelData.label
                    onTriggered: oskWindow.send(modelData.code)
                }
            }
            KeyButton {
                objectName: "keyEnter"
                label: "Enter"
                weight: 1.9
                accented: true
                onTriggered: oskWindow.send(28)
            }
        }

        // Row 4: Shift + ZXCVBNM,./ + Up + Shift
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            KeyButton {
                objectName: "keyShiftLower"
                label: "Shift"
                weight: 1.8
                accented: true
                active: oskWindow.shiftActive
                onTriggered: oskWindow.shiftActive = !oskWindow.shiftActive
            }
            Repeater {
                model: oskWindow.row4Keys
                delegate: KeyButton {
                    required property var modelData
                    objectName: "code" + modelData.code
                    label: oskWindow.shiftActive ? modelData.shifted : modelData.label
                    onTriggered: oskWindow.send(modelData.code)
                }
            }
            KeyButton {
                objectName: "keyUp"
                label: "↑"
                weight: 1.1
                accented: true
                repeatable: true
                onTriggered: oskWindow.send(103)
            }
            KeyButton {
                objectName: "keyRightShift"
                label: "Shift"
                weight: 1.7
                accented: true
                active: oskWindow.shiftActive
                onTriggered: oskWindow.shiftActive = !oskWindow.shiftActive
            }
        }

        // Row 5: Fn + Ctrl + Meta + Alt + Space + 한/영 + Left + Down + Right
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 5

            KeyButton {
                objectName: "keyFn"
                label: "Fn"
                weight: 1.2
                accented: true
                active: oskWindow.fnActive
                onTriggered: oskWindow.fnActive = !oskWindow.fnActive
            }
            KeyButton {
                objectName: "keyCtrl"
                label: "Ctrl"
                weight: 1.3
                accented: true
                active: oskWindow.ctrlActive
                onTriggered: oskWindow.ctrlActive = !oskWindow.ctrlActive
            }
            KeyButton {
                objectName: "keyMeta"
                label: "Meta"
                weight: 1.3
                accented: true
                active: oskWindow.metaActive
                onTriggered: oskWindow.metaActive = !oskWindow.metaActive
            }
            KeyButton {
                objectName: "keyAlt"
                label: "Alt"
                weight: 1.2
                accented: true
                active: oskWindow.altActive
                onTriggered: oskWindow.altActive = !oskWindow.altActive
            }
            KeyButton {
                objectName: "keySpace"
                label: qsTr("Space")
                weight: 5.0
                onTriggered: oskWindow.send(57)
            }
            KeyButton {
                objectName: "keyHangeul"
                label: qsTr("한/영")
                weight: 1.3
                accented: true
                onTriggered: oskWindow.send(122)
            }
            KeyButton {
                objectName: "keyLeft"
                label: "←"
                weight: 1.1
                accented: true
                repeatable: true
                onTriggered: oskWindow.send(105)
            }
            KeyButton {
                objectName: "keyDown"
                label: "↓"
                weight: 1.1
                accented: true
                repeatable: true
                onTriggered: oskWindow.send(108)
            }
            KeyButton {
                objectName: "keyRight"
                label: "→"
                weight: 1.1
                accented: true
                repeatable: true
                onTriggered: oskWindow.send(106)
            }
        }
    }
}
