// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0

// HoverHandler continues to work on disabled controls.
Item {
    id: hint
    anchors.fill: parent
    property string text: parent.text
    property var modelKey: text
    HoverHandler {
        id: hover
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    }
    ButtonHint {
        source: hint.parent
        text: hint.text
        modelKey: hint.modelKey
        active: hint.visible && hover.hovered && !hint.parent.down
    }
}
