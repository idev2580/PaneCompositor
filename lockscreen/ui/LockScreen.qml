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
    readonly property var wallpaper: controller.status.wallpaper
    readonly property int battery: controller.status.battery
    color: wallpaper.Color || "#17122b"
    focus: true

    Image {
        objectName: "lockWallpaper"
        anchors.fill: parent
        source: root.wallpaper.Type === "image" ? root.wallpaper.Path || "" : ""
        asynchronous: true
        clip: true
        fillMode: {
            switch (root.wallpaper.Fit) {
            case "contain": return Image.PreserveAspectFit
            case "stretch": return Image.Stretch
            case "center": return Image.Pad
            case "tile": return Image.Tile
            default: return Image.PreserveAspectCrop
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        color: "#66000000"
    }
    Label {
        objectName: "lockBattery"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        visible: root.battery >= 0
        text: root.battery + "%"
        color: "white"
        font.pixelSize: 17
        padding: 8
        background: Rectangle { radius: 10; color: "#9924465f" }
    }

    property date now: new Date()
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    // Only this window owns the input. A non-editable label has no
    // clipboard, undo history, selection or input method connection.
    property string secret: ""
    function append(value) {
        if (controller.busy || !value || /[\x00-\x1f\x7f]/.test(value)) return
        if (pinMode && (!/^[0-9]+$/.test(value) || secret.length + value.length > 32)) return
        secret += value
    }
    function erase() {
        if (controller.busy) return
        secret = secret.replace(/[\uD800-\uDBFF][\uDC00-\uDFFF]$|.$/, "")
    }
    function reset() {
        secret = ""
        passwordPad.reset()
    }
    function submit() {
        if (!controller.busy && secret.length) controller.submit(secret)
    }
    Keys.onPressed: event => {
        event.accepted = true
        if (event.key === Qt.Key_Escape) reset()
        else if (event.key === Qt.Key_Backspace) erase()
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) submit()
        else if (!(event.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) append(event.text)
    }

    Connections {
        target: root.controller
        function onAttemptChanged() { root.reset() }
        function onBusyChanged() { if (root.controller.busy) root.reset() }
        function onModeChanged() { root.reset() }
    }

    readonly property real available: height - (modeSwitch.visible
        ? modeSwitch.height + modeSwitch.anchors.bottomMargin + 12 : 12)

    ColumnLayout {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        transformOrigin: Item.Top
        scale: Math.min(1, (root.available - 12) / implicitHeight, (root.width - 12) / implicitWidth)
        y: Math.max(6, (root.available - implicitHeight * scale) / 2)
        spacing: 0

        Label {
            objectName: "lockTime"
            Layout.alignment: Qt.AlignHCenter
            text: Qt.formatDateTime(root.now, "HH:mm")
            color: "#ffffff"
            font.pixelSize: root.height < 760 ? 44 : 80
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
            visible: root.height >= 760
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
                Text {
                    objectName: "lockField"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    textFormat: Text.PlainText
                    elide: Text.ElideLeft
                    text: !root.secret.length ? (root.pinMode ? qsTr("PIN") : qsTr("Password"))
                        : showPassword.pressed && !root.pinMode ? root.secret
                        : "\u25cf".repeat(root.secret.length)
                    horizontalAlignment: root.pinMode ? Text.AlignHCenter : Text.AlignLeft
                    color: root.secret.length ? "white" : "#bed6e7"
                    font.pixelSize: root.pinMode && root.secret.length ? 22 : 16
                    font.letterSpacing: root.pinMode ? 6 : 0
                }
                IconKey {
                    id: showPassword
                    objectName: "lockShowPassword"
                    visible: !root.pinMode
                    enabled: !root.controller.busy
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fill: "transparent"
                    fillDown: "#2d5878"
                    iconSource: pressed ? Qt.resolvedUrl("icons/view-hidden.svg")
                                        : Qt.resolvedUrl("icons/view-visible.svg")
                    iconSize: 22
                }
                IconKey {
                    objectName: "lockSubmit"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    enabled: !root.controller.busy && root.secret.length > 0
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
            onDigitPressed: digit => root.append(digit)
            onBackspacePressed: root.erase()
        }
        PasswordPad {
            id: passwordPad
            objectName: "lockPasswordPad"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(620, root.width - 20)
            Layout.topMargin: 6
            visible: !root.pinMode
            enabled: !root.controller.busy
            onTyped: character => root.append(character)
            onErase: root.erase()
            onSubmit: root.submit()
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
            root.forceActiveFocus()
        }
    }
}
