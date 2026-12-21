// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: bar
    title: qsTr("Pane Shell Top Bar")
    color: shellBackground
    required property var applications
    required property var windows
    // State shown in the status button: NetworkControl, BluetoothControl,
    // AudioControl, BatteryControl (docs/design/ControlPanel.md D44).
    required property var network
    required property var bluetooth
    required property var audio
    required property var battery
    // Number of notifications held by NotificationServer (D44,
    // docs/design/Notifications.md).
    property int notificationCount: 0
    // Driven by BarScreens per target screen: orientation and width follow
    // the compositor output data, so rotation updates live.
    required property bool portrait
    required property bool positionTop
    required property int targetWidth
    width: targetWidth
    signal launcherRequested()
    signal controlsRequested()
    signal windowsRequested(string appId)
    // Apps and the taskbar on the left, up to the clock.
    RowLayout {
        objectName: "barLeftGroup"
        anchors.left: parent.left
        anchors.right: clock.visible ? clock.left : barRightGroup.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 8
        Button {
            id: launcherButton
            objectName: "launcherButton"
            text: qsTr("Apps")
            onClicked: bar.launcherRequested()
            contentItem: RowLayout {
                AppsIcon { color: launcherButton.palette.buttonText }
                Label {
                    text: launcherButton.text
                    color: launcherButton.palette.buttonText
                }
            }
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
    }
    // In the middle of the bar, whatever the two sides hold (D50).
    ClockWidget {
        id: clock
        anchors.centerIn: parent
        visible: !bar.portrait
    }
    RowLayout {
        id: barRightGroup
        objectName: "barRightGroup"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.rightMargin: 8
        spacing: 8
        // Opens the quick controls; includes the notification indicator because
        // notifications and quick controls share the same panel.
        Button {
            objectName: "controlsButton"
            Accessible.name: qsTr("Quick Controls")
            flat: true
            onClicked: bar.controlsRequested()
            contentItem: RowLayout {
                spacing: 6
                // Notification count: an empty circle without notifications.
                NotificationIndicator {
                    objectName: "notificationIndicator"
                    count: bar.notificationCount
                    color: bar.palette.buttonText
                }
                MuteIcon {
                    objectName: "muteIcon"
                    visible: bar.audio.selected !== "" && bar.audio.muted
                    color: bar.palette.buttonText
                }
                // Logo while Bluetooth is on, one dot per connected device.
                BluetoothStatusIcon {
                    objectName: "bluetoothStatusIcon"
                    visible: bar.bluetooth.available && bar.bluetooth.powered
                    connected: bar.bluetooth.connectedCount
                    color: bar.palette.buttonText
                }
                WifiStatusIcon {
                    objectName: "wifiStatusIcon"
                    color: bar.palette.buttonText
                    status: !bar.network.available || !bar.network.enabled ? "off"
                        : bar.network.activeState === "connected" ? "connected"
                        : bar.network.activeState === "connecting" ? "connecting"
                        : "disconnected"
                    // Same steps as 0-3 bars: <25 none, <50 one, <75 two, else three.
                    bars: Math.min(3, Math.floor((bar.network.activeStrength || 0) / 25))
                }
                BatteryIcon {
                    objectName: "batteryIcon"
                    visible: bar.battery.present
                    percentage: bar.battery.percentage
                    color: bar.palette.buttonText
                }
                Label {
                    objectName: "batteryPercentageLabel"
                    visible: bar.battery.present && bar.battery.showPercentage !== false
                    text: Math.round(bar.battery.percentage) + "%"
                    color: bar.palette.buttonText
                    font.pixelSize: 12
                }
            }
        }
    }
    // Edge line toward the screen content. Placed with y, not by swapping
    // anchors: while top and bottom anchors are both briefly set during a
    // swap, the line stretches to the bar's height and keeps it afterwards,
    // washing the whole bar out with its border colour.
    Rectangle {
        objectName: "barEdgeLine"
        y: bar.positionTop ? bar.height - height : 0
        width: parent.width
        height: 1
        color: Theme.border
    }
}
