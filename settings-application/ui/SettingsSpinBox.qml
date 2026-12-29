// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0

SpinBox {
    id: control
    background: ShellFieldBackground {}
    // Keep the style's indicator geometry and leave the editor untouched.
    ClickArea {
        parent: control.up.indicator
        anchors.fill: parent
        target: control
        mode: ClickArea.SpinUp
    }
    ClickArea {
        parent: control.down.indicator
        anchors.fill: parent
        target: control
        mode: ClickArea.SpinDown
    }
}
