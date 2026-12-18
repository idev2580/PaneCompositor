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
            }
            GridLayout {
                columns: 2
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Button {
                        id: wifiToggle
                        objectName: "wifiToggle"
                        text: qsTr("Wi-Fi")
                        // Second, smaller line: the network in use.
                        readonly property string detail: panel.network.activeState === "connected"
                            ? panel.network.activeSsid
                            : panel.network.activeState === "connecting"
                                ? qsTr("Connecting to %1\u2026").arg(panel.network.activeSsid) : ""
                        contentItem: ColumnLayout {
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: wifiToggle.text
                                color: wifiToggle.palette.buttonText
                            }
                            Label {
                                objectName: "wifiDetail"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                visible: text !== ""
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                text: wifiToggle.detail
                                color: wifiToggle.palette.buttonText
                            }
                        }
                        // Shows the daemon's state only: a click asks for the
                        // change and puts the binding back (D31).
                        checkable: true
                        checked: panel.network.available && panel.network.enabled
                        enabled: panel.network.available
                        Layout.fillWidth: true
                        onToggled: {
                            panel.network.setEnabled(checked)
                            checked = Qt.binding(() => panel.network.available && panel.network.enabled)
                        }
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
                        id: bluetoothToggle
                        objectName: "bluetoothToggle"
                        text: qsTr("Bluetooth")
                        // Second, smaller line: how many devices are connected.
                        readonly property string detail: panel.bluetooth.connectedCount > 0
                            ? qsTr("%n connected", "", panel.bluetooth.connectedCount) : ""
                        contentItem: ColumnLayout {
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: bluetoothToggle.text
                                color: bluetoothToggle.palette.buttonText
                            }
                            Label {
                                objectName: "bluetoothDetail"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                visible: text !== ""
                                font.pixelSize: 11
                                text: bluetoothToggle.detail
                                color: bluetoothToggle.palette.buttonText
                            }
                        }
                        checkable: true
                        checked: panel.bluetooth.available && panel.bluetooth.powered
                        enabled: panel.bluetooth.available
                        Layout.fillWidth: true
                        onToggled: {
                            panel.bluetooth.setPowered(checked)
                            checked = Qt.binding(() => panel.bluetooth.available && panel.bluetooth.powered)
                        }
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
