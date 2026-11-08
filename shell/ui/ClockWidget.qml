import QtQuick
import QtQuick.Controls

Label {
    id: clock
    objectName: "clock"
    property date currentTime: new Date()
    text: Qt.formatDateTime(currentTime, "ddd HH:mm")
    font.bold: true
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: clock.currentTime = new Date()
    }
}
