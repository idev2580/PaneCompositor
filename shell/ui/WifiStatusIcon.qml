// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Wi-Fi status drawn as a fan of three arcs and a dot, so it does not
// depend on an icon theme being available in the Pane session.
//   status "connected":    arcs up to `bars` (0-3) are lit
//   status "connecting":   all arcs blink
//   status "disconnected": all arcs dim
//   status "off":          dim, crossed out (Wi-Fi switched off or no device)
Canvas {
    id: icon
    property string status: "disconnected"
    property int bars: 0
    property color color: Theme.text
    property real blink: 1.0
    implicitWidth: 22
    implicitHeight: 18
    onStatusChanged: requestPaint()
    onBarsChanged: requestPaint()
    onColorChanged: requestPaint()
    onBlinkChanged: requestPaint()
    SequentialAnimation on blink {
        running: icon.status === "connecting"
        loops: Animation.Infinite
        onStopped: icon.blink = 1.0
        NumberAnimation { from: 1.0; to: 0.3; duration: 500 }
        NumberAnimation { from: 0.3; to: 1.0; duration: 500 }
    }
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const cx = width / 2
        const cy = height - 2
        const step = (height - 4) / 3
        for (let i = 0; i < 3; ++i) {
            const lit = icon.status === "connected" ? i < icon.bars
                : icon.status === "connecting"
            ctx.globalAlpha = lit ? (icon.status === "connecting" ? icon.blink : 1.0) : 0.3
            ctx.strokeStyle = icon.color
            ctx.lineWidth = 2
            ctx.beginPath()
            ctx.arc(cx, cy, step * (i + 1), Math.PI * 1.25, Math.PI * 1.75)
            ctx.stroke()
        }
        ctx.globalAlpha = icon.status === "off" ? 0.3 : 1.0
        ctx.fillStyle = icon.color
        ctx.beginPath()
        ctx.arc(cx, cy, 2, 0, Math.PI * 2)
        ctx.fill()
        if (icon.status === "off") {
            ctx.globalAlpha = 1.0
            ctx.strokeStyle = icon.color
            ctx.lineWidth = 2
            ctx.beginPath()
            ctx.moveTo(2, 2)
            ctx.lineTo(width - 2, height - 2)
            ctx.stroke()
        }
    }
}
