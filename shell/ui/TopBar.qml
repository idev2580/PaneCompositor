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
    // Optional PortalStatusControl: active ScreenCast/RemoteDesktop sessions.
    property var portalStatus: null
    // Driven by BarScreens per target screen: orientation and width follow
    // the compositor output data, so rotation updates live.
    required property bool portrait
    required property bool positionTop
    required property int targetWidth
    width: targetWidth
    signal launcherRequested()
    signal controlsRequested()
    signal portalStatusRequested()
    signal windowsRequested(string appId)
    // Measure full button labels independent of their visibility so narrow
    // portrait bars can collapse the labels to icon-only without a binding loop.
    TextMetrics {
        id: appsLabelMetrics
        text: launcherButton.text
    }
    TextMetrics {
        id: activityLabelMetrics
        text: qsTr("Activity")
    }
    // Space available to the left of the centred clock.
    readonly property real leftOfClockWidth: Math.max(0, (width - clock.implicitWidth) / 2 - 16)
    // Approximate width needed for Apps (icon + label) + spacing + Activity (icon + label + count).
    readonly property real portraitFullLeftWidth: appsLabelMetrics.width + activityLabelMetrics.width + 132
    readonly property bool compactPortraitLeft: portrait && leftOfClockWidth < portraitFullLeftWidth
    // Apps and the taskbar on the left, up to the clock.
    RowLayout {
        objectName: "barLeftGroup"
        anchors.left: parent.left
        anchors.right: clock.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 8
        Button {
            id: launcherButton
            objectName: "launcherButton"
            text: qsTr("Apps")
            Accessible.name: qsTr("Apps")
            ToolTip.visible: bar.compactPortraitLeft && hovered
            ToolTip.text: text
            background: Rectangle {
                radius: 6
                color: launcherButton.down ? launcherButton.palette.highlight : "transparent"
                border.width: launcherButton.visualFocus ? 1 : 0
                border.color: launcherButton.palette.buttonText
            }
            onClicked: bar.launcherRequested()
            contentItem: RowLayout {
                AppsIcon { color: launcherButton.palette.buttonText }
                Label {
                    objectName: "launcherButtonLabel"
                    visible: !bar.compactPortraitLeft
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
            compact: bar.compactPortraitLeft
            positionTop: bar.positionTop
            onWindowsRequested: function(appId) { bar.windowsRequested(appId) }
        }
    }
    // In the middle of the bar in both landscape and portrait (D50).
    ClockWidget {
        id: clock
        anchors.centerIn: parent
    }
    RowLayout {
        id: barRightGroup
        objectName: "barRightGroup"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.rightMargin: 8
        spacing: 8
        // Visible while ScreenCast or RemoteDesktop is active; opens the
        // session panel so the user can inspect or immediately stop sharing.
        Button {
            id: portalStatusButton
            objectName: "portalStatusButton"
            visible: bar.portalStatus !== null && bar.portalStatus.activeCount > 0
            Accessible.name: qsTr("Active Sharing & Remote Control")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Click to manage or stop active sharing")
            onClicked: bar.portalStatusRequested()
            contentItem: RowLayout {
                spacing: 6
                Rectangle {
                    implicitWidth: 8
                    implicitHeight: 8
                    radius: 4
                    color: Theme.error
                }
                Label {
                    objectName: "portalStatusLabel"
                    color: bar.palette.buttonText
                    font.pixelSize: 12
                    text: {
                        if (!bar.portalStatus) return ""
                        if (bar.portalStatus.hasRemoteDesktop) return qsTr("Controlling")
                        return qsTr("Sharing")
                    }
                }
            }
        }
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
