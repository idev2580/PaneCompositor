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

    ColumnLayout {
        anchors.centerIn: parent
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
            height: 44
            radius: 8
            color: "#24465f"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: 4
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
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    fill: "transparent"
                    fillDown: "#2d5878"
                    iconSource: checked ? Qt.resolvedUrl("icons/view-hidden.svg")
                                        : Qt.resolvedUrl("icons/view-visible.svg")
                    iconSize: 22
                }
                IconKey {
                    objectName: "lockSubmit"
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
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
        objectName: "lockModeSwitch"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        visible: root.controller.pinAvailable
        enabled: !root.controller.busy
        cornerRadius: height / 2
        leftPadding: 14
        rightPadding: 14
        topPadding: 8
        bottomPadding: 8
        iconSize: 18
        iconSource: root.pinMode ? Qt.resolvedUrl("icons/key.svg") : Qt.resolvedUrl("icons/dialpad.svg")
        text: root.pinMode ? qsTr("Use password") : qsTr("Use PIN")
        onClicked: {
            root.controller.setMode(root.pinMode ? "password" : "pin")
            field.forceActiveFocus()
        }
    }
}
