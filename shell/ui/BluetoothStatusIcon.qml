// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Bluetooth logo for the top bar, with one dot under it per connected
// device (docs/design/ControlPanel.md D44). Drawn so it needs no icon
// theme.
Canvas {
    id: icon
    property int connected: 0
    property color color: Theme.text
    // One dot per connected device.
    readonly property int shownDots: Math.max(0, connected)
    implicitWidth: Math.max(12, shownDots * 5 + 2)
    // Tall enough to keep the rune centred (in line with the other top bar
    // icons) with room for the dots below it. Even, like the 28 px row it
    // sits in, so it is placed on a whole pixel.
    implicitHeight: 28
    onConnectedChanged: requestPaint()
    onColorChanged: requestPaint()
    // A Canvas hidden at start gets no first paint, and a resize clears it.
    onVisibleChanged: if (visible) requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const cx = width / 2
        // The rune is 14 px high and always centred vertically, with or
        // without dots, so it lines up with the other top bar icons and does
        // not jump when a device connects. The dots go below it.
        const runeHeight = 14
        const top = Math.round((height - runeHeight) / 2)
        const bottom = top + runeHeight
        const mid = (top + bottom) / 2
        const arm = 3.5
        ctx.strokeStyle = icon.color
        ctx.lineWidth = 1.5
        ctx.lineJoin = "round"
        ctx.beginPath()
        // The rune: diagonal in, up the spine, out to the right and back.
        ctx.moveTo(cx - arm, mid - arm)
        ctx.lineTo(cx + arm, mid + arm)
        ctx.lineTo(cx, bottom)
        ctx.lineTo(cx, top)
        ctx.lineTo(cx + arm, mid - arm)
        ctx.lineTo(cx - arm, mid + arm)
        ctx.stroke()
        ctx.fillStyle = icon.color
        const start = cx - (icon.shownDots - 1) * 2.5
        for (let i = 0; i < icon.shownDots; ++i) {
            ctx.beginPath()
            ctx.arc(start + i * 5, bottom + 4, 1.5, 0, Math.PI * 2)
            ctx.fill()
        }
    }
}
