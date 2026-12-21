// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One lock window (docs/design/LockScreen.md 3, mockups in
// docs/design/lockscreen/). Every screen shows all of it (answer 8).
Rectangle {
    id: root
    required property var controller
    readonly property bool pinMode: controller.mode === "pin"
    color: "#181a20"

    property date now: new Date()
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    function submit() {
        if (field.text.length > 0) {
            root.controller.submit(field.text)
        }
    }

    Connections {
        target: root.controller
        function onAttemptChanged() { field.clear() }
        function onModeChanged() {
            field.clear()
            showPassword.checked = false
        }
    }

    // Space above the mode switch. On short screens the whole column is
    // scaled down to fit, but not below 0.85 (keys stay usable); on a
    // window under about 600 px it can then reach the switch.
    readonly property real available: height - (modeSwitch.visible
        ? modeSwitch.height + modeSwitch.anchors.bottomMargin + 12 : 12)

    ColumnLayout {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        transformOrigin: Item.Top
        // Not below 0.85, so 52 px keys stay at 44 px or more.
        scale: Math.min(1, Math.max(0.85, (root.available - 12) / implicitHeight))
        y: Math.max(6, (root.available - implicitHeight * scale) / 2)
        spacing: 0

        Label {
            objectName: "lockTime"
            Layout.alignment: Qt.AlignHCenter
            text: Qt.formatDateTime(root.now, "HH:mm")
            color: "#ffffff"
            font.pixelSize: 80
            font.weight: Font.Light
        }
        Label {
            objectName: "lockDate"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            text: Qt.formatDateTime(root.now, "yyyy-MM-dd(ddd)")
            color: "#d8ebfa"
            font.pixelSize: 22
        }
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 28
            width: 76
            height: 76
            radius: 38
            color: "#24465f"
            clip: true
            Image {
                anchors.fill: parent
                visible: root.controller.userIcon.toString().length > 0
                source: root.controller.userIcon
                fillMode: Image.PreserveAspectCrop
            }
            Image {
                anchors.centerIn: parent
                visible: root.controller.userIcon.toString().length === 0
                source: Qt.resolvedUrl("icons/user.svg")
                sourceSize.width: 48
                sourceSize.height: 48
            }
        }
        Label {
            objectName: "lockUser"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 12
            text: root.controller.userName
            color: "#ffffff"
            font.pixelSize: 20
        }
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 20
            width: 300
            height: 52
            radius: 8
            color: "#24465f"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: 2
                TextField {
                    id: field
                    objectName: "lockField"
                    Layout.fillWidth: true
                    focus: true
                    enabled: !root.controller.busy
                    echoMode: root.pinMode || !showPassword.checked
                        ? TextInput.Password : TextInput.Normal
                    passwordCharacter: "\u25cf"
                    inputMethodHints: root.pinMode
                        ? Qt.ImhDigitsOnly | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                        : Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                    validator: RegularExpressionValidator {
                        regularExpression: root.pinMode ? /[0-9]{0,32}/ : /.*/
                    }
                    horizontalAlignment: root.pinMode ? TextInput.AlignHCenter : TextInput.AlignLeft
                    placeholderText: root.pinMode ? qsTr("PIN") : qsTr("Password")
                    placeholderTextColor: "#bed6e7"
                    color: "#ffffff"
                    font.pixelSize: root.pinMode && text.length > 0 ? 22 : 16
                    font.letterSpacing: root.pinMode ? 6 : 0
                    background: null
                    onAccepted: root.submit()
                    Keys.onEscapePressed: clear()
                }
                IconKey {
                    id: showPassword
                    objectName: "lockShowPassword"
                    visible: !root.pinMode
                    checkable: true
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fill: "transparent"
                    fillDown: "#2d5878"
                    iconSource: checked ? Qt.resolvedUrl("icons/view-hidden.svg")
                                        : Qt.resolvedUrl("icons/view-visible.svg")
                    iconSize: 22
                }
                IconKey {
                    objectName: "lockSubmit"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    enabled: !root.controller.busy && field.text.length > 0
                    fill: "#b0e1ff"
                    fillDown: "#d8ebfa"
                    iconSource: Qt.resolvedUrl("icons/go-next.svg")
                    onClicked: root.submit()
                }
            }
        }
        Label {
            objectName: "lockError"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 10
            Layout.preferredHeight: 18
            text: root.controller.busy ? qsTr("Checking…") : root.controller.error
            color: root.controller.busy ? "#d8ebfa" : "#ffb9b9"
            font.pixelSize: 15
        }
        PinPad {
            objectName: "lockPinPad"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            visible: root.pinMode
            enabled: !root.controller.busy
            onDigitPressed: function(digit) {
                if (field.text.length < 32) field.insert(field.length, digit)
                field.forceActiveFocus()
            }
            onBackspacePressed: {
                field.remove(field.length - 1, field.length)
                field.forceActiveFocus()
            }
        }
    }

    IconKey {
        id: modeSwitch
        objectName: "lockModeSwitch"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        visible: root.controller.pinAvailable
        enabled: !root.controller.busy
        cornerRadius: height / 2
        // At least 44 px high: a finger target.
        implicitHeight: Math.max(44, implicitContentHeight + topPadding + bottomPadding)
        leftPadding: 16
        rightPadding: 16
        topPadding: 13
        bottomPadding: 13
        iconSize: 18
        iconSource: root.pinMode ? Qt.resolvedUrl("icons/key.svg") : Qt.resolvedUrl("icons/dialpad.svg")
        text: root.pinMode ? qsTr("Use password") : qsTr("Use PIN")
        onClicked: {
            root.controller.setMode(root.pinMode ? "password" : "pin")
            field.forceActiveFocus()
        }
    }
}
