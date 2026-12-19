import QtQuick
import QtQuick.Controls

// Notification count in the top bar: an empty circle without
// notifications, a filled circle with the count otherwise
// (docs/design/ControlPanel.md D44).
Item {
    id: indicator
    property int count: 0
    property color color: "white"
    implicitWidth: 20
    implicitHeight: 20
    Rectangle {
        objectName: "notificationCircle"
        anchors.centerIn: parent
        width: 16
        height: 16
        radius: 8
        color: indicator.count > 0 ? indicator.color : "transparent"
        border.color: indicator.color
        border.width: 1.5
        Label {
            objectName: "notificationCount"
            anchors.centerIn: parent
            visible: indicator.count > 0
            text: indicator.count > 99 ? "99+" : indicator.count
            font.pixelSize: indicator.count > 9 ? 8 : 10
            font.bold: true
            // Text cut out of the filled circle.
            color: indicator.color.hslLightness > 0.5 ? "black" : "white"
        }
    }
}
