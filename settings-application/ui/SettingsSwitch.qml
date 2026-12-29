// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0

Switch {
    id: control
    down: pressed || input.pressed
    indicator: Rectangle {
        implicitWidth: 44
        implicitHeight: 24
        x: control.text === "" ? (control.width - width) / 2
           : control.mirrored ? control.width - width - control.rightPadding : control.leftPadding
        y: (control.height - height) / 2
        radius: height / 2
        color: control.checked ? control.palette.highlight : control.palette.mid
        border.color: control.visualFocus ? Theme.focusRing : Theme.border
        border.width: control.visualFocus ? 2 : 1
        Rectangle {
            width: parent.height - 6
            height: width
            radius: width / 2
            y: 3
            x: 3 + (parent.width - width - 6)
                * (input.dragging ? input.previewPosition : control.visualPosition)
            color: control.checked ? control.palette.highlightedText : control.palette.window
        }
    }
    ClickArea {
        id: input
        anchors.fill: parent
        target: control
        mode: ClickArea.Switch
    }
}
