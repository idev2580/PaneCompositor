// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls

Button {
    id: button
    readonly property alias inputArea: input
    down: pressed || input.pressed
    ClickArea {
        id: input
        anchors.fill: parent
        target: button
    }
    property bool filled: false
    hoverEnabled: true
    background: ShellButtonBackground {
        control: button
        filled: button.filled
        implicitWidth: 100
        selected: button.checked || button.highlighted
    }
}
