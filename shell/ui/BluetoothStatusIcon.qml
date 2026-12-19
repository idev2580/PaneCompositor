import QtQuick

// Bluetooth logo for the top bar, with one dot under it per connected
// device (docs/design/ControlPanel.md D44). Drawn so it needs no icon
// theme.
Canvas {
    id: icon
    property int connected: 0
    property color color: "white"
    // One dot per connected device.
    readonly property int shownDots: Math.max(0, connected)
    implicitWidth: Math.max(12, shownDots * 5 + 2)
    implicitHeight: 20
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
        const top = 1
        const bottom = 14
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
            ctx.arc(start + i * 5, 18, 1.5, 0, Math.PI * 2)
            ctx.fill()
        }
    }
}
