import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        visible: !displayClient.available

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
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Retry")
            onClicked: displayClient.refresh()
        }
        Item {
            Layout.fillHeight: true
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 16
        visible: displayClient.available

        MonitorCanvas {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
        MonitorForm {
            Layout.preferredWidth: 320
            Layout.fillHeight: true
        }
    }
}
