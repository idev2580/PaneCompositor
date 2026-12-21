// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

Label {
    id: clock
    objectName: "clock"
    property date currentTime: new Date()
    // YYYY-MM-DD(Day) HH:MI, e.g. 2026-12-20(Sun) 05:18 (D50).
    text: Qt.formatDateTime(currentTime, "yyyy-MM-dd(ddd) HH:mm")
    font.bold: true
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: clock.currentTime = new Date()
    }
}
