// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Bluetooth settings: adapter power, name and visibility, and every
// device: connect, disconnect, pair, rename, trust, block, forget, and
// its address, type and battery level. Devices are searched for while the
// page is open. Pairing questions are answered in the control panel,
// whose agent the daemon talks to.
// Daemon methods: docs/controls/QuickControlsDbus.md (Bluetooth).
Kirigami.ScrollablePage {
    id: root

    // DaemonObject for /org/pane/Settings/Bluetooth.
    required property var bluetooth
    property bool showBack: false
    signal backClicked

    property bool available: false
    property bool powered: false
    property bool discovering: false
    property bool discoverable: false
    property string adapterName: ""
    property var devices: []
    // Addresses, paired devices first: the list's model, changed only
    // when a device comes or goes (rows read their values from devices).
    property var deviceKeys: []
    // Device whose details are open ("" when none).
    property string openAddress: ""
    readonly property var openDevice: deviceOf(openAddress)

    function setIfChanged(name, value) {
        if (JSON.stringify(root[name]) !== JSON.stringify(value))
            root[name] = value
    }
    function deviceOf(address) {
        return devices.find(each => each.address === address) || ({})
    }
    function reload() {
        available = bluetooth.call("GetAvailable") === true
        powered = bluetooth.call("GetPowered") === true
        discovering = bluetooth.call("GetDiscovering") === true
        discoverable = bluetooth.call("GetDiscoverable") === true
        adapterName = bluetooth.call("GetAdapterName") || ""
        setIfChanged("devices", bluetooth.call("GetDevices") || [])
        setIfChanged("deviceKeys", devices.slice().sort((a, b) => (b.paired ? 1 : 0) - (a.paired ? 1 : 0))
            .map(each => each.address))
        if (openAddress !== "" && deviceOf(openAddress).address === undefined)
            openAddress = ""
    }
    function statusText(device) {
        const parts = []
        if (device.state === "pairing") parts.push(qsTr("Pairing\u2026"))
        else if (device.state === "connecting") parts.push(qsTr("Connecting\u2026"))
        else if (device.error) parts.push(qsTr("Failed: %1").arg(device.error))
        else if (device.connected) parts.push(qsTr("Connected"))
        else if (device.paired) parts.push(qsTr("Paired"))
        if (device.battery >= 0) parts.push(qsTr("Battery %1%").arg(device.battery))
        if (device.blocked) parts.push(qsTr("Blocked"))
        return parts.join(" \u00B7 ")
    }

    title: qsTr("Bluetooth")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    // Devices are searched for while the page is shown.
    readonly property bool searching: visible && powered
    onSearchingChanged: bluetooth.call(searching ? "StartDiscovery" : "StopDiscovery")
    Component.onCompleted: reload()
    Component.onDestruction: if (searching) bluetooth.call("StopDiscovery")
    Connections {
        target: root.bluetooth
        function onDaemonSignal(name, args) { root.reload() }
        function onRestarted() { root.reload() }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Label {
            visible: !root.available
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.bluetooth.available ? qsTr("No Bluetooth adapter.") : qsTr("Settings daemon unavailable.")
        }
        Kirigami.FormLayout {
            visible: root.available
            Layout.fillWidth: true
            SettingsSwitch {
                objectName: "bluetoothPower"
                Kirigami.FormData.label: qsTr("Bluetooth:")
                checked: root.powered
                onToggled: {
                    root.bluetooth.call("SetPowered", [checked])
                    root.reload()
                    checked = Qt.binding(() => root.powered)
                }
            }
            RowLayout {
                enabled: root.powered
                Kirigami.FormData.label: qsTr("Adapter name:")
                TextField {
                    background: ShellFieldBackground {}
                    id: adapterField
                    objectName: "bluetoothAdapterName"
                    text: root.adapterName
                    onAccepted: renameAdapter.click()
                }
                ShellToolButton {
                    id: renameAdapter
                    objectName: "bluetoothAdapterRename"
                    enabled: adapterField.text.trim() !== "" && adapterField.text !== root.adapterName
                    icon.source: "qrc:/pane/icons/drive_file_rename_outline.svg"
                    display: AbstractButton.IconOnly
                    text: qsTr("Rename")
                    SettingsHint {}
                    onClicked: {
                        root.bluetooth.call("SetAdapterName", [adapterField.text.trim()])
                        root.reload()
                    }
                }
            }
            SettingsSwitch {
                objectName: "bluetoothDiscoverable"
                enabled: root.powered
                Kirigami.FormData.label: qsTr("Visible to other devices:")
                checked: root.discoverable
                onToggled: {
                    root.bluetooth.call("SetDiscoverable", [checked])
                    root.reload()
                    checked = Qt.binding(() => root.discoverable)
                }
            }
        }

        RowLayout {
            visible: root.powered
            Layout.fillWidth: true
            Kirigami.Heading { level: 3; text: qsTr("Devices"); Layout.fillWidth: true }
            BusyIndicator {
                objectName: "bluetoothSearching"
                visible: root.discovering
                running: visible
                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
            }
        }
        Repeater {
            objectName: "bluetoothDevices"
            // Paired devices first, then the ones found by the search.
            model: root.powered ? root.deviceKeys : []
            delegate: ColumnLayout {
                id: deviceRow
                required property string modelData
                readonly property var device: root.deviceOf(modelData)
                readonly property bool open: root.openAddress === modelData
                objectName: "device-" + modelData
                Layout.fillWidth: true
                spacing: 0
                ShellItemDelegate {
                    id: deviceButton
                    objectName: "deviceButton"
                    Layout.fillWidth: true
                    onClicked: root.openAddress = deviceRow.open ? "" : deviceRow.device.address
                    contentItem: RowLayout {
                        z: 1 // Keep Connect and Details above the row's ClickArea.
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            source: "qrc:/pane/icons/bluetooth.svg"
                            sourceSize: Qt.size(22, 22)
                            color: deviceButton.palette.text
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: deviceRow.device.connected
                                text: deviceRow.device.name
                            }
                            Label {
                                objectName: "deviceStatus"
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                visible: text !== ""
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                color: deviceRow.device.error ? Kirigami.Theme.negativeTextColor : deviceButton.palette.text
                                text: root.statusText(deviceRow.device)
                            }
                        }
                        BusyIndicator {
                            visible: deviceRow.device.state === "pairing" || deviceRow.device.state === "connecting"
                            running: visible
                            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                        }
                        ShellToolButton {
                            objectName: "deviceConnect"
                            icon.source: deviceRow.device.connected ? "qrc:/pane/icons/link_off.svg"
                                : deviceRow.device.paired ? "qrc:/pane/icons/link.svg"
                                : "qrc:/pane/icons/add.svg"
                            display: AbstractButton.IconOnly
                            text: deviceRow.device.connected ? qsTr("Disconnect")
                                : deviceRow.device.paired ? qsTr("Connect") : qsTr("Pair")
                            SettingsHint {}
                            onClicked: root.bluetooth.call(deviceRow.device.connected ? "Disconnect"
                                : deviceRow.device.paired ? "Connect" : "Pair", [deviceRow.device.address])
                        }
                        ShellToolButton {
                            objectName: "deviceMore"
                            checkable: true
                            checked: deviceRow.open
                            icon.source: "qrc:/pane/icons/settings.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Details")
                            SettingsHint {}
                            onToggled: root.openAddress = checked ? deviceRow.device.address : ""
                        }
                    }
                }
            }
        }
        // Details of the chosen device. Kept out of the list, so a device
        // found meanwhile does not rebuild it while a name is typed.
        Kirigami.FormLayout {
            objectName: "deviceDetails"
            visible: root.openAddress !== "" && root.powered
            Layout.fillWidth: true
            Label {
                Kirigami.FormData.label: qsTr("Address:")
                text: root.openDevice.address || ""
            }
            Label {
                Kirigami.FormData.label: qsTr("Type:")
                text: root.openDevice.type || ""
            }
            RowLayout {
                Kirigami.FormData.label: qsTr("Name:")
                TextField {
                    background: ShellFieldBackground {}
                    id: nameField
                    objectName: "deviceName"
                    text: root.openDevice.name || ""
                    onAccepted: renameDevice.click()
                }
                ShellToolButton {
                    id: renameDevice
                    objectName: "deviceRename"
                    enabled: nameField.text.trim() !== "" && nameField.text !== root.openDevice.name
                    icon.source: "qrc:/pane/icons/drive_file_rename_outline.svg"
                    display: AbstractButton.IconOnly
                    text: qsTr("Rename")
                    SettingsHint {}
                    onClicked: {
                        root.bluetooth.call("SetDeviceName", [root.openDevice.address, nameField.text.trim()])
                        root.reload()
                    }
                }
            }
            CheckBox {
                down: pressed || input1.pressed
                ClickArea { id: input1; anchors.fill: parent; target: parent }
                objectName: "deviceTrusted"
                Kirigami.FormData.label: qsTr("Trusted (connects without asking):")
                checked: root.openDevice.trusted === true
                onToggled: {
                    root.bluetooth.call("SetTrusted", [root.openDevice.address, checked])
                    root.reload()
                    checked = Qt.binding(() => root.openDevice.trusted === true)
                }
            }
            CheckBox {
                down: pressed || input2.pressed
                ClickArea { id: input2; anchors.fill: parent; target: parent }
                objectName: "deviceBlocked"
                Kirigami.FormData.label: qsTr("Blocked:")
                checked: root.openDevice.blocked === true
                onToggled: {
                    root.bluetooth.call("SetBlocked", [root.openDevice.address, checked])
                    root.reload()
                    checked = Qt.binding(() => root.openDevice.blocked === true)
                }
            }
            ShellButton {
                objectName: "deviceForget"
                visible: root.openDevice.paired === true
                icon.source: "qrc:/pane/icons/delete.svg"
                text: qsTr("Forget")
                onClicked: {
                    const address = root.openAddress
                    root.openAddress = ""
                    root.bluetooth.call("Forget", [address])
                }
            }
        }
    }
}
