// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0

Item {
    id: hint
    anchors.fill: parent
    // A disabled button can still explain its action.
    HoverHandler { id: hover }
    ButtonHint {
        source: hint.parent
        text: hint.parent.text
        active: hover.hovered
    }
}
