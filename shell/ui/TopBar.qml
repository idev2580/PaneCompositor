import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: bar
    title: qsTr("Pane Shell Top Bar")
    width: Screen.width
    signal launcherRequested()
    signal controlsRequested()
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 8
        Button {
            objectName: "launcherButton"
            text: qsTr("Apps")
            onClicked: bar.launcherRequested()
        }
        Label { text: "Pane"; font.bold: true }
        Item { Layout.fillWidth: true }
        ClockWidget { }
        Button {
            objectName: "controlsButton"
            text: qsTr("Controls")
            onClicked: bar.controlsRequested()
        }
    }
    Label {
        anchors.centerIn: parent
        text: qsTr("Workspace 1")
        font.bold: true
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#30ffffff" }
}
