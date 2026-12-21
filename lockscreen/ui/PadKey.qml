// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

// One digit key of the PIN pad.
AbstractButton {
    id: key
    required property string digit
    implicitWidth: 76
    implicitHeight: 52
    focusPolicy: Qt.NoFocus
    background: Rectangle {
        radius: height / 2
        color: key.down ? "#357fa6" : key.hovered ? "#2d5878" : "#24465f"
    }
    contentItem: Text {
        text: key.digit
        color: "#ffffff"
        font.pixelSize: 26
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
