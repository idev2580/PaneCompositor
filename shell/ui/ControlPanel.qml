import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    title: qsTr("Quick Controls")
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Quick Controls"); font.bold: true; Layout.fillWidth: true }
            Button { text: qsTr("Close"); onClicked: panel.hide() }
        }
        GridLayout {
            columns: 2
            Layout.fillWidth: true
            Button { text: qsTr("Wi-Fi"); checkable: true; checked: true; Layout.fillWidth: true }
            Button { text: qsTr("Bluetooth"); checkable: true; Layout.fillWidth: true }
            Button { text: qsTr("Night Light"); checkable: true; Layout.fillWidth: true }
            Button { text: qsTr("Do Not Disturb"); checkable: true; Layout.fillWidth: true }
        }
        Label { text: qsTr("Volume") }
        Slider { from: 0; to: 100; value: 65; stepSize: 1; Layout.fillWidth: true }
        Label { text: qsTr("Brightness") }
        Slider { from: 0; to: 100; value: 80; stepSize: 1; Layout.fillWidth: true }
        Button { text: qsTr("Open Settings"); enabled: false; Layout.fillWidth: true }
        Item { Layout.fillHeight: true }
    }
}
