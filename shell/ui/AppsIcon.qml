// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Application grid (3 x 3 squares) for the top bar's Apps button
// (docs/design/ControlPanel.md D50). Drawn, like the status icons, so it
// needs no icon theme.
Item {
    id: icon
    property color color: "white"
    implicitWidth: 20
    implicitHeight: 20
    Grid {
        anchors.centerIn: parent
        columns: 3
        spacing: 2
        Repeater {
            model: 9
            Rectangle {
                width: 5
                height: 5
                radius: 1
                color: icon.color
            }
        }
    }
}
