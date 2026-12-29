// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0

Switch {
    id: control
    down: pressed || input.pressed
    ClickArea {
        id: input
        anchors.fill: parent
        target: control
        mode: ClickArea.Switch
    }
    indicator: Rectangle {
        implicitWidth: 48
        implicitHeight: 26
        x: !control.text ? (control.width - width) / 2
            : control.mirrored ? control.width - width - control.rightPadding : control.leftPadding
        y: (control.height - height) / 2
        radius: height / 2
        color: control.checked ? Theme.accent : Theme.surfacePressed
        border.color: control.visualFocus ? Theme.focusRing : Theme.textDisabled
        opacity: control.enabled ? 1 : 0.5
        Rectangle {
            readonly property real position: input.dragging ? input.previewPosition : control.visualPosition
            x: 3 + position * (parent.width - width - 6)
            y: 3
            width: height
            height: parent.height - 6
            radius: height / 2
            color: control.checked ? Theme.textOnAccent : Theme.text
        }
    }
}
