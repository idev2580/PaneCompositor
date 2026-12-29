// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Pane.Input 1.0

// Full-screen overlay consent dialog for ScreenCast, RemoteDesktop, and
// interactive Screenshot requests (same visual system as pane-polkit-agent).
Window {
    id: dialog
    required property var controller
    property var colors: null
    property string selectedKind: "monitor"
    property int selectedIndex: 0
    property bool grantKeyboard: true
    property bool grantPointer: true
    property bool grantTouch: true
    property bool rememberCheck: false

    visible: false
    color: Theme.scrim
    title: qsTr("Permission Request")

    component ConsentButton: Button {
        down: pressed || area.pressed
        ClickArea { id: area; anchors.fill: parent; target: parent }
    }
    component ConsentCheck: CheckBox {
        down: pressed || area.pressed
        ClickArea { id: area; anchors.fill: parent; target: parent }
    }

    Binding {
        target: Theme
        property: "dark"
        when: dialog.colors !== null
        value: dialog.colors ? dialog.colors.colorScheme !== "light" : true
    }
    Binding {
        target: Theme
        property: "mainColor"
        when: dialog.colors !== null
        value: dialog.colors && dialog.colors.mainColor === "blue" ? "blue" : "purple"
    }

    palette.window: Theme.background
    palette.base: Theme.surface
    palette.alternateBase: Theme.surface
    palette.button: Theme.surface
    palette.brightText: Theme.textOnAccent
    palette.dark: Theme.accent
    palette.mid: Theme.surfacePressed
    palette.midlight: Theme.surfacePressed
    palette.light: Theme.surfaceHover
    palette.shadow: Theme.shadow
    palette.highlight: Theme.focusRing
    palette.highlightedText: Theme.text
    palette.placeholderText: Theme.textSecondary
    palette.toolTipBase: Theme.surface
    palette.toolTipText: Theme.text
    palette.link: Theme.accentText
    palette.active.windowText: Theme.text
    palette.active.text: Theme.text
    palette.active.buttonText: Theme.text
    palette.inactive.windowText: Theme.text
    palette.inactive.text: Theme.text
    palette.inactive.buttonText: Theme.text
    palette.disabled.windowText: Theme.textDisabled
    palette.disabled.text: Theme.textDisabled
    palette.disabled.buttonText: Theme.textDisabled

    function resetSelection() {
        if (!dialog.controller) return
        selectedKind = dialog.controller.allowMonitors ? "monitor" : "window"
        selectedIndex = 0
        grantKeyboard = dialog.controller.allowKeyboard
        grantPointer = dialog.controller.allowPointer
        grantTouch = dialog.controller.allowTouch
        rememberCheck = dialog.controller.allowPersist
    }

    function currentChoices() {
        if (!dialog.controller) return []
        return selectedKind === "window" ? dialog.controller.windows : dialog.controller.monitors
    }

    Connections {
        target: dialog.controller
        function onChanged() {
            if (dialog.controller && dialog.controller.active) {
                dialog.resetSelection()
            }
        }
    }

    Shortcut {
        sequence: StandardKey.Cancel
        onActivated: if (dialog.controller) dialog.controller.reject()
    }

    Rectangle {
        objectName: "consentCard"
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 480)
        height: content.implicitHeight + 48
        radius: 12
        color: palette.window
        border.width: 1
        border.color: Theme.border

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 24
            spacing: 12

            Label {
                objectName: "consentTitle"
                font.bold: true
                font.pixelSize: 18
                text: {
                    if (!dialog.controller) return ""
                    if (dialog.controller.mode === "screenshot") return qsTr("Take Screenshot")
                    if (dialog.controller.askRemoteDesktop && dialog.controller.askScreenCast) {
                        return qsTr("Share Screen & Control Desktop")
                    }
                    if (dialog.controller.askRemoteDesktop) return qsTr("Control Desktop")
                    return qsTr("Share Screen")
                }
            }

            Label {
                objectName: "consentAppLabel"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textSecondary
                text: {
                    if (!dialog.controller) return ""
                    const appName = dialog.controller.appId !== ""
                        ? dialog.controller.appId
                        : qsTr("An application")
                    if (dialog.controller.askRemoteDesktop) {
                        return qsTr("%1 is requesting permission to view or control your desktop.").arg(appName)
                    }
                    if (dialog.controller.mode === "screenshot") {
                        return qsTr("%1 wants to capture a screenshot.").arg(appName)
                    }
                    return qsTr("%1 wants to share or record your screen.").arg(appName)
                }
            }

            RowLayout {
                visible: dialog.controller !== null && dialog.controller.askScreenCast
                    && dialog.controller.allowMonitors && dialog.controller.allowWindows
                spacing: 8
                ConsentButton {
                    objectName: "monitorTabButton"
                    text: qsTr("Monitor")
                    checkable: true
                    checked: dialog.selectedKind === "monitor"
                    onClicked: {
                        dialog.selectedKind = "monitor"
                        dialog.selectedIndex = 0
                    }
                }
                ConsentButton {
                    objectName: "windowTabButton"
                    text: qsTr("Window")
                    checkable: true
                    checked: dialog.selectedKind === "window"
                    onClicked: {
                        dialog.selectedKind = "window"
                        dialog.selectedIndex = 0
                    }
                }
            }

            ListView {
                id: sourceList
                objectName: "sourceList"
                visible: dialog.controller !== null && dialog.controller.askScreenCast
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(180, Math.max(44, count * 40))
                clip: true
                spacing: 4
                model: dialog.currentChoices()
                delegate: ItemDelegate {
                    id: sourceItem
                    objectName: "source" + index
                    down: pressed || sourceArea.pressed
                    ClickArea { id: sourceArea; anchors.fill: parent; target: sourceItem }
                    required property int index
                    required property var modelData
                    width: sourceList.width
                    height: 36
                    text: modelData.label || modelData.id || ""
                    highlighted: dialog.selectedIndex === index
                    palette.highlightedText: Theme.textOnAccent
                    background: Rectangle {
                        radius: 8
                        color: sourceItem.highlighted
                            ? (sourceItem.down ? Theme.accentPressed
                                : sourceItem.hovered ? Theme.accentHover : Theme.accent)
                            : (sourceItem.down ? Theme.surfacePressed
                                : sourceItem.hovered ? Theme.surfaceHover : "transparent")
                        border.width: sourceItem.activeFocus ? 1 : 0
                        border.color: Theme.focusRing
                    }
                    onClicked: dialog.selectedIndex = index
                }
            }

            ColumnLayout {
                visible: dialog.controller !== null && dialog.controller.askRemoteDesktop
                spacing: 4
                Label {
                    font.bold: true
                    text: qsTr("Allowed input devices")
                }
                ConsentCheck {
                    objectName: "keyboardCheck"
                    visible: dialog.controller !== null && dialog.controller.allowKeyboard
                    text: qsTr("Keyboard")
                    checked: dialog.grantKeyboard
                    onToggled: dialog.grantKeyboard = checked
                }
                ConsentCheck {
                    objectName: "pointerCheck"
                    visible: dialog.controller !== null && dialog.controller.allowPointer
                    text: qsTr("Mouse / Pointer")
                    checked: dialog.grantPointer
                    onToggled: dialog.grantPointer = checked
                }
                ConsentCheck {
                    objectName: "touchCheck"
                    visible: dialog.controller !== null && dialog.controller.allowTouch
                    text: qsTr("Touchscreen")
                    checked: dialog.grantTouch
                    onToggled: dialog.grantTouch = checked
                }
            }

            ConsentCheck {
                objectName: "rememberCheck"
                visible: dialog.controller !== null && dialog.controller.allowPersist
                text: qsTr("Remember this permission")
                checked: dialog.rememberCheck
                onToggled: dialog.rememberCheck = checked
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                ConsentButton {
                    id: cancelButton
                    objectName: "cancelButton"
                    text: qsTr("Cancel")
                    background: Rectangle {
                        radius: 8
                        color: cancelButton.down ? Theme.surfacePressed
                            : cancelButton.hovered ? Theme.surfaceHover : "transparent"
                        border.width: cancelButton.activeFocus ? 1 : 0
                        border.color: Theme.focusRing
                    }
                    onClicked: if (dialog.controller) dialog.controller.reject()
                }
                ConsentButton {
                    objectName: "allowButton"
                    text: dialog.controller && dialog.controller.mode === "screenshot"
                        ? qsTr("Capture")
                        : qsTr("Allow")
                    highlighted: true
                    palette.mid: Theme.accentPressed
                    enabled: {
                        if (!dialog.controller) return false
                        if (dialog.controller.askScreenCast && dialog.currentChoices().length === 0) {
                            return false
                        }
                        if (dialog.controller.askRemoteDesktop
                                && !dialog.grantKeyboard && !dialog.grantPointer && !dialog.grantTouch) {
                            return false
                        }
                        return true
                    }
                    onClicked: {
                        if (!dialog.controller) return
                        const items = dialog.currentChoices()
                        const chosen = (items.length > 0 && dialog.selectedIndex < items.length)
                            ? items[dialog.selectedIndex]
                            : { id: "", label: "" }
                        dialog.controller.accept(
                            dialog.selectedKind,
                            chosen.id || "",
                            chosen.label || "",
                            dialog.grantKeyboard,
                            dialog.grantPointer,
                            dialog.grantTouch,
                            dialog.rememberCheck
                        )
                    }
                }
            }
        }
    }
}
