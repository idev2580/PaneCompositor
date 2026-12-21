// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Gear for the quick controls' settings button (docs/design/ControlPanel.md
// D50). Drawn, like the status icons, so it needs no icon theme.
Canvas {
    id: icon
    property color color: "white"
    implicitWidth: 20
    implicitHeight: 20
    onColorChanged: requestPaint()
    // A Canvas hidden at start gets no first paint, and a resize clears it.
    onVisibleChanged: if (visible) requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const cx = width / 2
        const cy = height / 2
        const outer = Math.min(width, height) / 2
        const root = outer * 0.72
        const hole = outer * 0.3
        const teeth = 8
        const step = 2 * Math.PI / teeth
        // Angle 0 points right; teeth start a little off so one sits on top.
        const start = -Math.PI / 2 - step * 0.3
        function point(radius, angle) { return [cx + radius * Math.cos(angle), cy + radius * Math.sin(angle)] }
        ctx.fillStyle = icon.color
        ctx.fillRule = Qt.OddEvenFill
        ctx.beginPath()
        for (let i = 0; i < teeth; ++i) {
            const base = start + i * step
            const corners = [point(root, base), point(outer, base + step * 0.1),
                point(outer, base + step * 0.5), point(root, base + step * 0.6)]
            for (let j = 0; j < corners.length; ++j) {
                if (i === 0 && j === 0) ctx.moveTo(corners[j][0], corners[j][1])
                else ctx.lineTo(corners[j][0], corners[j][1])
            }
        }
        ctx.closePath()
        // The hole, cut out by the odd-even fill rule.
        ctx.moveTo(cx + hole, cy)
        ctx.arc(cx, cy, hole, 0, 2 * Math.PI, true)
        ctx.closePath()
        ctx.fill()
    }
}
