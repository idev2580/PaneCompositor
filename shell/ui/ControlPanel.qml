// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Quick controls. Every control talks to the settings daemon through the
// C++ clients passed in (NetworkControl, BluetoothControl,
// RotationControl, BrightnessControl, AudioControl); see
// docs/design/ControlPanel.md. Below the controls the panel lists the
// received notifications (NotificationServer, D49). Night Light and Do Not Disturb are still
// placeholders (D6).
PanelWindow {
    id: panel
    title: qsTr("Quick Controls")
    required property var network
    required property var bluetooth
    required property var osk
    required property var rotation
    required property var brightness
    required property var audio
    // NotificationServer: the panel doubles as the notification center (D49).
    required property var notifications
    // SettingsLauncher: the gear button starts the settings application (D50).
    required property var settingsApp
    // The surface covers the screen except the bar; the panel is drawn on
    // the right and the transparent rest closes it when pressed (D50).
    width: Screen.width
    color: "transparent"
    onVisibleChanged: if (!visible) pages.pop(null)
    // Shows the panel on the Wi-Fi ("wifi") or Bluetooth ("bluetooth")
    // page, e.g. when a password or pairing question arrives (D46).
    // "wifi", "bluetooth" or "" (main page).
    function currentPage() {
        const name = pages.currentItem ? pages.currentItem.objectName : ""
        return name === "wifiPage" ? "wifi"
            : name === "bluetoothPage" ? "bluetooth"
            : name === "oskPage" ? "osk" : ""
    }
    function openPage(name) {
        visible = true
        const wanted = name === "wifi" ? "wifiPage" : "bluetoothPage"
        if (pages.currentItem && pages.currentItem.objectName === wanted) return
        pages.pop(null)
        pages.push(name === "wifi" ? wifiPage : bluetoothPage)
    }
    DismissArea {
        objectName: "controlPanelOutside"
        anchors.fill: parent
        onDismissed: panel.dismiss()
    }
    Rectangle {
        objectName: "controlSheet"
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 360
        color: "#f0181a20"
        // Presses on the panel's own empty space stay in the panel instead
        // of reaching the area that closes it.
        MouseArea { anchors.fill: parent }
        StackView {
            id: pages
            objectName: "controlPages"
            anchors.fill: parent
            anchors.margins: 18
            clip: true
            initialItem: mainPage
            // Back to the main page: a question kept waiting may be shown.
            onCurrentItemChanged: panel.pageChanged()
        }
    }
    signal pageChanged()
    Component {
        id: mainPage
        ColumnLayout {
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Quick Controls"); font.bold: true; Layout.fillWidth: true }
                // Replaces the former "Open Settings" button (D50).
                ToolButton {
                    id: settingsButton
                    objectName: "settingsButton"
                    hoverEnabled: true
                    padding: 8
                    background: Rectangle {
                        color: "transparent"
                        radius: 6
                        border.width: settingsButton.hovered || settingsButton.visualFocus ? 1 : 0
                        border.color: settingsButton.palette.buttonText
                    }
                    Accessible.name: qsTr("Settings")
                    onClicked: {
                        panel.settingsApp.open()
                        panel.dismiss()
                    }
                    contentItem: Item {
                        implicitWidth: 20
                        implicitHeight: 20
                        GearIcon {
                            anchors.fill: parent
                            color: panel.palette.buttonText
                        }
                    }
                }
            }
            GridLayout {
                columns: 2
                uniformCellWidths: true
                Layout.fillWidth: true
                Layout.fillHeight: false
                ConnectivityTile {
                    key: "wifi"
                    title: qsTr("Wi-Fi")
                    pageTitle: qsTr("Wi-Fi networks")
                    enabled: panel.network.available
                    powered: enabled && panel.network.enabled
                    symbol: powered ? "qrc:/pane/icons/wifi.svg" : "qrc:/pane/icons/wifi_off.svg"
                    detail: panel.network.activeState === "connected" ? panel.network.activeSsid
                        : panel.network.activeState === "connecting"
                            ? qsTr("Connecting to %1…").arg(panel.network.activeSsid) : ""
                    onPowerRequested: value => panel.network.setEnabled(value)
                    onPageRequested: pages.push(wifiPage)
                }
                ConnectivityTile {
                    key: "bluetooth"
                    title: qsTr("Bluetooth")
                    pageTitle: qsTr("Bluetooth devices")
                    enabled: panel.bluetooth.available
                    powered: enabled && panel.bluetooth.powered
                    symbol: "qrc:/pane/icons/bluetooth.svg"
                    detail: panel.bluetooth.connectedCount > 0
                        ? qsTr("%n connected", "", panel.bluetooth.connectedCount) : ""
                    onPowerRequested: value => panel.bluetooth.setPowered(value)
                    onPageRequested: pages.push(bluetoothPage)
                }
                ConnectivityTile {
                    key: "osk"
                    title: qsTr("Keyboard")
                    pageTitle: qsTr("On-screen keyboard")
                    enabled: panel.osk.available
                    powered: enabled && panel.osk.enabled
                    symbol: "qrc:/pane/icons/keyboard.svg"
                    detail: panel.osk.mode === "pinned" ? qsTr("Pinned")
                        : panel.osk.mode === "auto" ? qsTr("Auto")
                        : panel.osk.mode === "enabled" ? qsTr("On")
                        : qsTr("Off")
                    onPowerRequested: value => panel.osk.toggleEnabled(value)
                    onPageRequested: pages.push(oskPage)
                }
                Button {
                    objectName: "autoRotateToggle"
                    text: qsTr("Auto Rotate")
                    // Same pressed and focus colours as the Wi-Fi toggle.
                    palette.mid: checked ? Theme.accentPressed : Theme.surfacePressed
                    palette.highlight: Theme.focusRing
                    checkable: true
                    checked: panel.rotation.autoRotate
                    enabled: panel.rotation.available
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onToggled: {
                        panel.rotation.setAutoRotate(checked)
                        checked = Qt.binding(() => panel.rotation.autoRotate)
                    }
                }
                // Not implemented yet (D6); disabled so they do not look like
                // working switches.
                Button { text: qsTr("Night Light"); enabled: false; Layout.fillWidth: true }
                Button { text: qsTr("Do Not Disturb"); enabled: false; Layout.fillWidth: true }
            }
            DeviceSlider {
                objectName: "volumeSlider"
                title: qsTr("Volume")
                devices: panel.audio.devices
                labelKey: "label"
                idKey: "device"
                selected: panel.audio.selected
                level: panel.audio.volume
                onSelectRequested: function(id) { panel.audio.select(id) }
                onLevelRequested: function(value) { panel.audio.setVolume(value) }
            }
            DeviceSlider {
                objectName: "brightnessSlider"
                title: qsTr("Brightness")
                devices: panel.brightness.devices
                labelKey: "label"
                idKey: "output"
                selected: panel.brightness.selected
                level: panel.brightness.brightness
                // Never down to a dark screen (D42).
                minimum: 0.01
                onSelectRequested: function(id) { panel.brightness.select(id) }
                onLevelRequested: function(value) { panel.brightness.setBrightness(value) }
            }
            // Explicit line between the quick controls and the
            // notifications (requirement 7, D50).
            Rectangle {
                objectName: "notificationSeparator"
                Layout.fillWidth: true
                implicitHeight: 1
                color: "#66f5f6f7"
            }
            // The rest of the panel: received notifications (D49).
            NotificationList {
                objectName: "notificationList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                notifications: panel.notifications
            }
        }
    }
    Component {
        id: wifiPage
        WifiPage {
            objectName: "wifiPage"
            network: panel.network
            onBackRequested: pages.pop()
            onSettingsOpened: panel.visible = false
        }
    }
    Component {
        id: bluetoothPage
        BluetoothPage {
            objectName: "bluetoothPage"
            bluetooth: panel.bluetooth
            onBackRequested: pages.pop()
        }
    }
    Component {
        id: oskPage
        OskPage {
            objectName: "oskPage"
            osk: panel.osk
            onBackRequested: pages.pop()
        }
    }
}
