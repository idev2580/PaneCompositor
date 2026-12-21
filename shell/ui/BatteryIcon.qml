// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Battery outline filled to the charge level (docs/design/ControlPanel.md
// D44). Drawn so it needs no icon theme.
Canvas {
    id: icon
    // 0-100.
    property real percentage: 0
    property color color: Theme.text
    implicitWidth: 24
    implicitHeight: 14
    onPercentageChanged: requestPaint()
    onColorChanged: requestPaint()
    // A Canvas hidden at start gets no first paint, and a resize clears it.
    onVisibleChanged: if (visible) requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const bodyWidth = width - 3
        ctx.strokeStyle = icon.color
        ctx.fillStyle = icon.color
        ctx.lineWidth = 1.5
        ctx.strokeRect(1, 1, bodyWidth - 1, height - 2)
        // Terminal nub.
        ctx.fillRect(bodyWidth, height * 0.3, 2.5, height * 0.4)
        const level = Math.max(0, Math.min(100, icon.percentage)) / 100
        ctx.fillRect(3, 3, (bodyWidth - 5) * level, height - 6)
    }
}
