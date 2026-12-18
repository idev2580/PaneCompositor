pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Quick controls. Every control talks to the settings daemon through the
// C++ clients passed in (NetworkControl, BluetoothControl,
// RotationControl, BrightnessControl, AudioControl); see
// docs/design/ControlPanel.md. Night Light and Do Not Disturb are still
// placeholders (D6).
PanelWindow {
    id: panel
    title: qsTr("Quick Controls")
    required property var network
    required property var bluetooth
    required property var rotation
    required property var brightness
    required property var audio
    onVisibleChanged: if (!visible) pages.pop(null)
    StackView {
        id: pages
        objectName: "controlPages"
        anchors.fill: parent
        anchors.margins: 18
        initialItem: mainPage
    }
    Component {
        id: mainPage
        ColumnLayout {
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Quick Controls"); font.bold: true; Layout.fillWidth: true }
                Button { text: qsTr("Close"); onClicked: panel.hide() }
            }
            GridLayout {
                columns: 2
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Button {
                        objectName: "wifiToggle"
                        text: qsTr("Wi-Fi")
                        checkable: true
                        checked: panel.network.enabled
                        enabled: panel.network.available
                        Layout.fillWidth: true
                        onToggled: panel.network.setEnabled(checked)
                    }
                    ToolButton {
                        objectName: "wifiPageButton"
                        text: "\u203A"
                        enabled: panel.network.available
                        onClicked: pages.push(wifiPage)
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Button {
                        objectName: "bluetoothToggle"
                        text: qsTr("Bluetooth")
                        checkable: true
                        checked: panel.bluetooth.powered
                        enabled: panel.bluetooth.available
                        Layout.fillWidth: true
                        onToggled: panel.bluetooth.setPowered(checked)
                    }
                    ToolButton {
                        objectName: "bluetoothPageButton"
                        text: "\u203A"
                        enabled: panel.bluetooth.available
                        onClicked: pages.push(bluetoothPage)
                    }
                }
                Button {
                    objectName: "autoRotateToggle"
                    text: qsTr("Auto Rotate")
                    checkable: true
                    checked: panel.rotation.autoRotate
                    enabled: panel.rotation.available
                    Layout.fillWidth: true
                    onToggled: panel.rotation.setAutoRotate(checked)
                }
                Button { text: qsTr("Night Light"); checkable: true; Layout.fillWidth: true }
                Button { text: qsTr("Do Not Disturb"); checkable: true; Layout.fillWidth: true }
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
                onSelectRequested: function(id) { panel.brightness.select(id) }
                onLevelRequested: function(value) { panel.brightness.setBrightness(value) }
            }
            Button { text: qsTr("Open Settings"); enabled: false; Layout.fillWidth: true }
            Item { Layout.fillHeight: true }
        }
    }
    Component {
        id: wifiPage
        WifiPage {
            network: panel.network
            onBackRequested: pages.pop()
        }
    }
    Component {
        id: bluetoothPage
        BluetoothPage {
            bluetooth: panel.bluetooth
            onBackRequested: pages.pop()
        }
    }
}
