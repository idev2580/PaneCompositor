// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// A tap anywhere on the strip opposite the bar closes the launcher.
// DismissArea ignores swipes.
DismissArea {
    id: zone
    objectName: "launcherExitZone"
    // Side the sheet is on, and its corner radius: the concave corner
    // fillets meet the sheet's rounded corners without overlapping it, so
    // translucent colours do not double-blend along the seam.
    required property bool sheetAbove
    property int sheetRadius: 0
    Canvas {
        id: backgroundCanvas
        objectName: "launcherExitZoneBackground"
        property color color: Theme.launcherExitBackground
        x: 0
        y: zone.sheetAbove ? -zone.sheetRadius : 0
        width: zone.width
        height: zone.height + zone.sheetRadius
        onColorChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: zone
            function onSheetAboveChanged() { backgroundCanvas.requestPaint() }
            function onSheetRadiusChanged() { backgroundCanvas.requestPaint() }
        }
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width
            const h = height
            if (w <= 0 || h <= 0) return
            const r = Math.max(0, Math.min(zone.sheetRadius, w / 2, h))
            ctx.fillStyle = color
            ctx.beginPath()
            if (zone.sheetAbove) {
                ctx.moveTo(0, 0)
                if (r > 0) ctx.arc(r, 0, r, Math.PI, Math.PI / 2, true)
                ctx.lineTo(w - r, r)
                if (r > 0) ctx.arc(w - r, 0, r, Math.PI / 2, 0, true)
                ctx.lineTo(w, h)
                ctx.lineTo(0, h)
            } else {
                ctx.moveTo(0, 0)
                ctx.lineTo(w, 0)
                ctx.lineTo(w, h)
                if (r > 0) ctx.arc(w - r, h, r, 0, -Math.PI / 2, true)
                ctx.lineTo(r, h - r)
                if (r > 0) ctx.arc(r, h, r, -Math.PI / 2, -Math.PI, true)
            }
            ctx.closePath()
            ctx.fill()
        }
    }
    Row {
        anchors.centerIn: parent
        spacing: 10
        Item {
            objectName: "launcherExitIcon"
            width: 24
            height: 24
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: [45, -45]
                Rectangle {
                    required property int modelData
                    anchors.centerIn: parent
                    width: 22
                    height: 2.5
                    radius: 1.25
                    color: "#ffffff"
                    rotation: modelData
                    antialiasing: true
                }
            }
        }
        Text {
            objectName: "launcherExitLabel"
            text: qsTr("Close")
            font.pixelSize: 16
            color: "#ffffff"
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
