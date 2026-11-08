import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: clock
    objectName: "launcherClock"
    required property bool compact
    property date currentTime: new Date()
    spacing: 0
    Label {
        objectName: "launcherTime"
        text: Qt.formatTime(clock.currentTime, "HH:mm")
        font.pixelSize: clock.compact ? 64 : 88
        font.weight: Font.Light
        color: "#ffffff"
    }
    Label {
        objectName: "launcherDate"
        text: clock.currentTime.toLocaleDateString(Qt.locale(), "dddd, MMMM d")
        font.pixelSize: clock.compact ? 18 : 22
        color: "#d8ebfa"
    }
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: clock.currentTime = new Date()
    }
}
