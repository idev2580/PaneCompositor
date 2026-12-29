// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls

MenuItem {
    id: button
    readonly property alias inputArea: input
    down: pressed || input.pressed
    ClickArea {
        id: input
        anchors.fill: parent
        target: button
        // A window-backed Menu can also activate its highlighted item on
        // release (dragging in from a parent menu). This press started here:
        // only ClickArea should dispatch it, including for a right click.
        onPressedChanged: if (pressed) button.highlighted = false
    }
    hoverEnabled: !input.pressed
    palette.text: enabled ? Theme.text : Theme.textDisabled
    palette.windowText: enabled ? Theme.text : Theme.textDisabled
    palette.buttonText: enabled ? Theme.text : Theme.textDisabled
    palette.highlightedText: enabled ? Theme.text : Theme.textDisabled
    background: ShellButtonBackground {
        control: button
        implicitWidth: 200
        selected: false
        highlighted: button.highlighted
    }
}
