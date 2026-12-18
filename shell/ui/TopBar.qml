import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: bar
    title: qsTr("Pane Shell Top Bar")
    color: shellBackground
    required property var applications
    required property var windows
    // Wi-Fi state for the status button (NetworkControl).
    required property var network
    // Driven by BarScreens per target screen: orientation and width follow
    // the compositor output data, so rotation updates live.
    required property bool portrait
    required property bool positionTop
    required property int targetWidth
    width: targetWidth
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
            positionTop: bar.positionTop
            onWindowsRequested: function(appId) { bar.windowsRequested(appId) }
        }
        ClockWidget { visible: !bar.portrait }
        // Opens the quick controls; shows the Wi-Fi state instead of a label.
        Button {
            objectName: "controlsButton"
            Accessible.name: qsTr("Quick Controls")
            flat: true
            onClicked: bar.controlsRequested()
            contentItem: WifiStatusIcon {
                objectName: "wifiStatusIcon"
                color: bar.palette.buttonText
                status: !bar.network.available || !bar.network.enabled ? "off"
                    : bar.network.activeState === "connected" ? "connected"
                    : bar.network.activeState === "connecting" ? "connecting"
                    : "disconnected"
                // Same steps as 0-3 bars: <25 none, <50 one, <75 two, else three.
                bars: Math.min(3, Math.floor((bar.network.activeStrength || 0) / 25))
            }
        }
    }
    // Edge line toward the screen content. Placed with y, not by swapping
    // anchors: while top and bottom anchors are both briefly set during a
    // swap, the line stretches to the bar's height and keeps it afterwards,
    // washing the whole bar out with its translucent white.
    Rectangle {
        objectName: "barEdgeLine"
        y: bar.positionTop ? bar.height - height : 0
        width: parent.width
        height: 1
        color: "#30ffffff"
    }
}
