pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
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
        return name === "wifiPage" ? "wifi" : name === "bluetoothPage" ? "bluetooth" : ""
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
                    objectName: "settingsButton"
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
                        icon.source: panel.network.available && panel.network.enabled ? "qrc:/pane/icons/wifi.svg" : "qrc:/pane/icons/wifi_off.svg"
                        contentItem: ColumnLayout {
                            spacing: 0
                            IconImage {
                                objectName: "wifiToggleIcon"
                                Layout.alignment: Qt.AlignHCenter
                                source: wifiToggle.icon.source
                                sourceSize: Qt.size(22, 22)
                                color: wifiToggle.palette.buttonText
                            }
                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: wifiToggle.text
                                color: wifiToggle.checked ? wifiToggle.palette.brightText : wifiToggle.palette.buttonText
                            }
                            Label {
                                objectName: "wifiDetail"
                                Layout.fillWidth: true
                                Layout.preferredWidth: 0
                                horizontalAlignment: Text.AlignHCenter
                                textFormat: Text.PlainText
                                maximumLineCount: 1
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                text: wifiToggle.detail
                                color: wifiToggle.checked ? wifiToggle.palette.brightText : wifiToggle.palette.buttonText
                            }
                        }
                        // Shows the daemon's state only: a click asks for the
                        // change and puts the binding back (D31).
                        // Checked toggles: pressed goes to a darker main colour
                        // and the focus outline is the focus ring colour, so
                        // both show on the main colour (PanelWindow.qml).
                        palette.mid: checked ? Theme.accentPressed : Theme.surfacePressed
                        palette.highlight: Theme.focusRing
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
                        icon.source: "qrc:/pane/icons/chevron_right.svg"
                        display: AbstractButton.IconOnly
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        text: qsTr("Wi-Fi networks")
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
                        icon.source: "qrc:/pane/icons/bluetooth.svg"
                        contentItem: ColumnLayout {
                            spacing: 0
                            IconImage {
                                objectName: "bluetoothToggleIcon"
                                Layout.alignment: Qt.AlignHCenter
                                source: bluetoothToggle.icon.source
                                sourceSize: Qt.size(22, 22)
                                color: bluetoothToggle.palette.buttonText
                            }
                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: bluetoothToggle.text
                                color: bluetoothToggle.checked ? bluetoothToggle.palette.brightText : bluetoothToggle.palette.buttonText
                            }
                            Label {
                                objectName: "bluetoothDetail"
                                Layout.fillWidth: true
                                Layout.preferredWidth: 0
                                horizontalAlignment: Text.AlignHCenter
                                textFormat: Text.PlainText
                                maximumLineCount: 1
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                text: bluetoothToggle.detail
                                color: bluetoothToggle.checked ? bluetoothToggle.palette.brightText : bluetoothToggle.palette.buttonText
                            }
                        }
                        // Checked toggles: pressed goes to a darker main colour
                        // and the focus outline is the focus ring colour, so
                        // both show on the main colour (PanelWindow.qml).
                        palette.mid: checked ? Theme.accentPressed : Theme.surfacePressed
                        palette.highlight: Theme.focusRing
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
                        icon.source: "qrc:/pane/icons/chevron_right.svg"
                        display: AbstractButton.IconOnly
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        text: qsTr("Bluetooth devices")
                        enabled: panel.bluetooth.available
                        onClicked: pages.push(bluetoothPage)
                    }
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
}
