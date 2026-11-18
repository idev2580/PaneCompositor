import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root

    width: 960
    height: 640
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: qsTr("Display Settings")

    DisplayPanel {
        anchors.fill: parent
    }
}
