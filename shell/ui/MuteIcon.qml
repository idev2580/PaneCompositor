// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Speaker with a cross, shown in the top bar while the default output is
// muted (docs/design/ControlPanel.md D44). Drawn, like WifiStatusIcon, so
// it needs no icon theme.
Canvas {
    id: icon
    property color color: Theme.text
    implicitWidth: 20
    implicitHeight: 18
    onColorChanged: requestPaint()
    // A Canvas hidden at start gets no first paint, and a resize clears it.
    onVisibleChanged: if (visible) requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const h = height
        ctx.fillStyle = icon.color
        // Speaker body and cone.
        ctx.beginPath()
        ctx.moveTo(1, h * 0.35)
        ctx.lineTo(5, h * 0.35)
        ctx.lineTo(10, h * 0.12)
        ctx.lineTo(10, h * 0.88)
        ctx.lineTo(5, h * 0.65)
        ctx.lineTo(1, h * 0.65)
        ctx.closePath()
        ctx.fill()
        // Cross.
        ctx.strokeStyle = icon.color
        ctx.lineWidth = 2
        ctx.beginPath()
        ctx.moveTo(13, h * 0.32)
        ctx.lineTo(19, h * 0.68)
        ctx.moveTo(19, h * 0.32)
        ctx.lineTo(13, h * 0.68)
        ctx.stroke()
    }
}
