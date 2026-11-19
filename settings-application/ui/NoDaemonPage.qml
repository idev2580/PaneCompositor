import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Shown instead of everything while the settings daemon is unreachable.
Pane {
    id: root

    required property var displayClient

    padding: 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Item {
            Layout.fillHeight: true
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("The settings daemon is not available.")
            font.bold: true
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Start the compositor (it launches the daemon), then reopen Settings.")
        }
        Button {
            objectName: "retryButton"
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Retry")
            onClicked: displayClient.refresh()
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
