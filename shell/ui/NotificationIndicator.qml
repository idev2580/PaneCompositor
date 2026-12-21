// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

// Notification count in the top bar: an empty circle without
// notifications, a filled circle with the count otherwise
// (docs/design/ControlPanel.md D44).
Item {
    id: indicator
    property int count: 0
    property color color: Theme.text
    implicitWidth: 20
    implicitHeight: 20
    Rectangle {
        objectName: "notificationCircle"
        anchors.centerIn: parent
        width: 16
        height: 16
        radius: 8
        color: indicator.count > 0 ? Theme.accent : "transparent"
        border.color: indicator.count > 0 ? Theme.accent : indicator.color
        border.width: 1.5
        // Measures the tight bounding rectangle of the digits, so they are
        // centred by what is drawn rather than by the line box (which also
        // holds the space for accents and descenders and puts digits off
        // centre). Measured at 16 times the size: measured at the label's own
        // 8 px, "12" came out 1 px taller than drawn (2026-12-20 render check),
        // which put two-digit counts 1 px low.
        TextMetrics {
            id: countMetrics
            objectName: "notificationCountMetrics"
            readonly property real scale: 16
            font: Qt.font({
                family: countLabel.font.family,
                styleName: countLabel.font.styleName,
                weight: countLabel.font.weight,
                italic: countLabel.font.italic,
                letterSpacing: countLabel.font.letterSpacing * scale,
                pixelSize: countLabel.font.pixelSize * scale
            })
            text: countLabel.text
        }
        Label {
            id: countLabel
            objectName: "notificationCount"
            // Places the centre of the tight bounding rectangle on the centre
            // of the circle.
            x: parent.width / 2 - (countMetrics.tightBoundingRect.x + countMetrics.tightBoundingRect.width / 2) / countMetrics.scale
            y: parent.height / 2 - baselineOffset - (countMetrics.tightBoundingRect.y + countMetrics.tightBoundingRect.height / 2) / countMetrics.scale
            visible: indicator.count > 0
            text: indicator.count > 99 ? "99+" : indicator.count
            font.pixelSize: indicator.count > 9 ? 8 : 10
            font.bold: true
            color: Theme.textOnAccent
        }
    }
}
