// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

Window {
    id: toast
    width: 272
    height: 88
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
    property string label
    property real level
    function display(name, value) {
        if (value < 0) return
        label = name
        level = value
        show()
        expiry.restart()
    }
    Timer {
        id: expiry
        interval: 1500
        onTriggered: toast.hide()
    }
    Rectangle {
        anchors.fill: parent
        radius: 16
        color: Theme.background
        border.color: Theme.border
        Text {
            x: 24
            y: 16
            text: toast.label
            color: Theme.text
            font.pixelSize: 18
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 24
            y: 16
            text: Math.round(toast.level * 100) + "%"
            color: Theme.text
            font.pixelSize: 18
            font.bold: true
        }
        Rectangle {
            x: 24
            y: 56
            width: parent.width - 48
            height: 8
            radius: 4
            color: Theme.surfacePressed
            Rectangle {
                width: parent.width * Math.min(1, toast.level)
                height: parent.height
                radius: 4
                color: Theme.accent
            }
        }
    }
}
