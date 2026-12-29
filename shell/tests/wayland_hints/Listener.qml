// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// A plain client beneath the hint. Its Wayland trace records actual seat events.
Window {
    width: 1280
    height: 676
    visible: true
    flags: Qt.FramelessWindowHint
    color: "#336699"
    MouseArea { anchors.fill: parent }
}
