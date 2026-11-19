import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: bar
    title: qsTr("Pane Shell Top Bar")
    color: shellBackground
    required property var applications
    required property var windows
    // Driven by BarScreens per target screen: orientation and width follow
    // the compositor output data, so rotation updates live.
    required property bool portrait
    required property bool positionTop
    required property int targetWidth
    width: targetWidth
    signal launcherRequested()
    signal controlsRequested()
    signal windowsRequested(string appId)
    signal menuRequested(string appId, real clickX, real barWidth)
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
            onIconMenuRequested: function(appId, clickX, barWidth) { bar.menuRequested(appId, clickX, barWidth) }
        }
        ClockWidget { visible: !bar.portrait }
        Button {
            objectName: "controlsButton"
            text: qsTr("Controls")
            onClicked: bar.controlsRequested()
        }
    }
    Rectangle {
        anchors.top: bar.positionTop ? undefined : parent.top
        anchors.bottom: bar.positionTop ? parent.bottom : undefined
        width: parent.width
        height: 1
        color: "#30ffffff"
    }
}
