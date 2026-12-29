// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0

// One digit key of the PIN pad.
AbstractButton {
    id: key
    required property string digit
    implicitWidth: 76
    implicitHeight: 52
    focusPolicy: Qt.NoFocus
    down: pressed || area.pressed
    ClickArea { id: area; anchors.fill: parent; target: key }
    background: Rectangle {
        radius: height / 2
        color: key.down ? Theme.surfacePressed : key.hovered ? Theme.surfaceHover : Theme.surface
        border.width: 1
        border.color: Theme.tileBorder
    }
    contentItem: Text {
        text: key.digit
        color: Theme.text
        font.pixelSize: 26
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
