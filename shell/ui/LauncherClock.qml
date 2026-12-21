// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: clock
    objectName: "launcherClock"
    required property bool compact
    required property bool browsing
    property real collapseProgress: browsing ? 1 : 0
    readonly property int animationDuration: 240
    Behavior on collapseProgress {
        NumberAnimation { duration: clock.animationDuration; easing.type: Easing.InOutCubic }
    }
    property date currentTime: new Date()
    spacing: 0
    Label {
        objectName: "launcherTime"
        text: Qt.formatTime(clock.currentTime, "HH:mm")
        font.pixelSize: (clock.compact ? 64 : 88) * (1 - clock.collapseProgress) + 32 * clock.collapseProgress
        font.weight: Font.Light
        color: Theme.text
    }
    Label {
        objectName: "launcherDate"
        text: clock.currentTime.toLocaleDateString(Qt.locale(), "dddd, MMMM d")
        font.pixelSize: (clock.compact ? 18 : 22) * (1 - clock.collapseProgress) + 14 * clock.collapseProgress
        color: Theme.textSecondary
    }
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: clock.currentTime = new Date()
    }
}
