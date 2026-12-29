// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

Item {
    id: root
    objectName: "lockForm"
    required property var controller
    readonly property bool pinMode: controller.mode === "pin"
    readonly property int battery: controller.status.battery
    focus: true

    Label {
        objectName: "lockBattery"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        visible: root.battery >= 0
        text: root.battery + "%"
        color: Theme.text
        font.pixelSize: 17
        padding: 8
        background: Rectangle {
            radius: 8
            color: Qt.alpha(Theme.background, 0.85)
            border.width: 1
            border.color: Theme.border
        }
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
    onSecretChanged: showPassword.mask()
    onActiveFocusChanged: if (!activeFocus) showPassword.mask()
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
        if (passwordPad.item) passwordPad.item.reset()
    }
    function submit() {
        showPassword.mask()
        if (!controller.busy && secret.length) controller.submit(secret)
    }
    Keys.onPressed: event => {
        showPassword.mask()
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
            color: Theme.text
            font.pixelSize: root.height < 760 ? 44 : 80
            font.weight: Font.Light
        }
        Label {
            objectName: "lockDate"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            text: Qt.formatDateTime(root.now, "yyyy-MM-dd(ddd)")
            color: Theme.textSecondary
            font.pixelSize: 22
        }
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 28
            visible: root.height >= 760
            width: 76
            height: 76
            radius: 38
            color: Theme.surface
            border.width: 1
            border.color: Theme.tileBorder
            clip: true
            Image {
                anchors.fill: parent
                visible: root.controller.userIcon.toString().length > 0
                source: root.controller.userIcon
                fillMode: Image.PreserveAspectCrop
            }
            IconImage {
                anchors.centerIn: parent
                visible: root.controller.userIcon.toString().length === 0
                source: Qt.resolvedUrl("icons/user.svg")
                sourceSize.width: 48
                sourceSize.height: 48
                color: Theme.text
            }
        }
        Label {
            objectName: "lockUser"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 12
            text: root.controller.userName
            color: Theme.text
            font.pixelSize: 20
        }
        Rectangle {
            objectName: "lockInputBox"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 20
            width: 300
            height: 52
            radius: 8
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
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
                        : showPassword.revealing ? root.secret
                        : "\u25cf".repeat(root.secret.length)
                    horizontalAlignment: root.pinMode ? Text.AlignHCenter : Text.AlignLeft
                    color: root.secret.length ? Theme.text : Theme.textSecondary
                    font.pixelSize: root.pinMode && root.secret.length ? 22 : 16
                    font.letterSpacing: root.pinMode ? 6 : 0
                }
                IconKey {
                    id: showPassword
                    objectName: "lockShowPassword"
                    visible: !root.pinMode
                    enabled: !root.controller.busy
                    property bool previewPending: false
                    property bool mouseReveal: false
                    readonly property bool revealing: visible && enabled && root.activeFocus
                        && (mouseReveal || preview.running)
                    function mask() {
                        previewPending = false
                        mouseReveal = false
                        preview.stop()
                    }
                    onVisibleChanged: if (!visible) mask()
                    onEnabledChanged: if (!enabled) mask()
                    onPointerChanged: (held, leftMouse) => {
                        if (!held) {
                            mouseReveal = false
                            // A valid click follows synchronously; a canceled
                            // press must not arm a later accessibility action.
                            Qt.callLater(() => { if (!down) previewPending = false })
                            return
                        }
                        mask()
                        if (root.activeFocus && root.secret.length) {
                            mouseReveal = leftMouse
                            previewPending = !leftMouse
                        }
                    }
                    // Only ClickArea's confirmed left action can start the
                    // preview. Its physical mouse click must not extend it.
                    Connections {
                        target: showPassword
                        function onClicked() {
                            if (showPassword.previewPending) preview.restart()
                            showPassword.previewPending = false
                        }
                    }
                    Timer { id: preview; interval: 1000 }
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fill: "transparent"
                    fillHover: Theme.surfaceHover
                    fillDown: Theme.surfacePressed
                    iconColor: Theme.text
                    borderWidth: 0
                    iconSource: revealing ? Qt.resolvedUrl("icons/view-hidden.svg")
                                        : Qt.resolvedUrl("icons/view-visible.svg")
                    iconSize: 22
                }
                IconKey {
                    objectName: "lockSubmit"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    enabled: !root.controller.busy && root.secret.length > 0
                    fill: Theme.accent
                    fillHover: Theme.accentHover
                    fillDown: Theme.accentPressed
                    iconColor: Theme.textOnAccent
                    borderWidth: 0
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
            color: root.controller.busy ? Theme.textSecondary : Theme.error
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
        Loader {
            id: passwordPad
            active: !root.pinMode
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(620, root.width - 20)
            Layout.topMargin: 6
            visible: !root.pinMode
            enabled: !root.controller.busy
            sourceComponent: PasswordPad {
                objectName: "lockPasswordPad"
                onShiftedChanged: showPassword.mask()
                onTyped: character => root.append(character)
                onErase: root.erase()
                onSubmit: root.submit()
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
        fill: Qt.alpha(Theme.background, 0.85)
        fillHover: Theme.surfaceHover
        fillDown: Theme.surfacePressed
        borderColor: Theme.border
        iconColor: Theme.text
        labelColor: Theme.text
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
