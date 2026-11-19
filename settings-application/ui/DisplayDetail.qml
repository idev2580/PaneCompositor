import QtQuick
import QtQuick.Layouts

// Display category content. Side-by-side when there is room, stacked in a
// column otherwise (narrow full-screen detail).
Item {
    id: root

    required property var displayClient

    readonly property bool stacked: width < 640

    RowLayout {
        anchors.fill: parent
        spacing: 16
        visible: !root.stacked

        MonitorCanvas {
            objectName: "monitorCanvas"
            Layout.fillWidth: true
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
        MonitorForm {
            objectName: "monitorForm"
            Layout.preferredWidth: 320
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        visible: root.stacked

        MonitorCanvas {
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            displayClient: root.displayClient
        }
        MonitorForm {
            Layout.fillWidth: true
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
    }
}
