import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: bar
    title: qsTr("Pane Shell Top Bar")
    color: shellBackground
    required property var applications
    required property var windows
    width: Screen.width
    readonly property bool portrait: Screen.height > Screen.width
    signal launcherRequested()
    signal controlsRequested()
    signal windowsRequested(string appId)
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
        Taskbar {
            Layout.fillWidth: true
            Layout.fillHeight: true
            applications: bar.applications
            windows: bar.windows
            portrait: bar.portrait
            onWindowsRequested: function(appId) { bar.windowsRequested(appId) }
        }
        ClockWidget { visible: !bar.portrait }
        Button {
            objectName: "controlsButton"
            text: qsTr("Controls")
            onClicked: bar.controlsRequested()
        }
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#30ffffff" }
}
