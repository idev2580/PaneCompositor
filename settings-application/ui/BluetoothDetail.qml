pragma ComponentBehavior: Bound
import QtQuick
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
    // Device whose details are open ("" when none).
    property string openAddress: ""

    function reload() {
        available = bluetooth.call("GetAvailable") === true
        powered = bluetooth.call("GetPowered") === true
        discovering = bluetooth.call("GetDiscovering") === true
        discoverable = bluetooth.call("GetDiscoverable") === true
        adapterName = bluetooth.call("GetAdapterName") || ""
        devices = bluetooth.call("GetDevices") || []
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

    Component.onCompleted: {
        reload()
        if (powered) bluetooth.call("StartDiscovery")
    }
    Component.onDestruction: bluetooth.call("StopDiscovery")
    onPoweredChanged: if (powered) bluetooth.call("StartDiscovery")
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
            Switch {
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
                    id: adapterField
                    objectName: "bluetoothAdapterName"
                    text: root.adapterName
                    onAccepted: renameAdapter.clicked()
                }
                ToolButton {
                    id: renameAdapter
                    objectName: "bluetoothAdapterRename"
                    enabled: adapterField.text.trim() !== "" && adapterField.text !== root.adapterName
                    icon.source: "qrc:/pane/icons/edit-rename.svg"
                    display: AbstractButton.IconOnly
                    text: qsTr("Rename")
                    ToolTip.visible: hovered
                    ToolTip.text: text
                    onClicked: {
                        root.bluetooth.call("SetAdapterName", [adapterField.text.trim()])
                        root.reload()
                    }
                }
            }
            Switch {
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
            model: root.powered ? root.devices.slice().sort((a, b) => (b.paired ? 1 : 0) - (a.paired ? 1 : 0)) : []
            delegate: ColumnLayout {
                id: deviceRow
                required property var modelData
                readonly property bool open: root.openAddress === modelData.address
                objectName: "device-" + modelData.address
                Layout.fillWidth: true
                spacing: 0
                ItemDelegate {
                    id: deviceButton
                    Layout.fillWidth: true
                    onClicked: root.openAddress = deviceRow.open ? "" : deviceRow.modelData.address
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            source: "qrc:/pane/icons/network-bluetooth.svg"
                            sourceSize: Qt.size(22, 22)
                            color: deviceButton.palette.text
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: deviceRow.modelData.connected
                                text: deviceRow.modelData.name
                            }
                            Label {
                                objectName: "deviceStatus"
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                visible: text !== ""
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                color: deviceRow.modelData.error ? Kirigami.Theme.negativeTextColor : deviceButton.palette.text
                                text: root.statusText(deviceRow.modelData)
                            }
                        }
                        BusyIndicator {
                            visible: deviceRow.modelData.state === "pairing" || deviceRow.modelData.state === "connecting"
                            running: visible
                            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                        }
                        ToolButton {
                            objectName: "deviceConnect"
                            icon.source: deviceRow.modelData.connected ? "qrc:/pane/icons/network-disconnect.svg"
                                : deviceRow.modelData.paired ? "qrc:/pane/icons/network-connect.svg"
                                : "qrc:/pane/icons/list-add.svg"
                            display: AbstractButton.IconOnly
                            text: deviceRow.modelData.connected ? qsTr("Disconnect")
                                : deviceRow.modelData.paired ? qsTr("Connect") : qsTr("Pair")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onClicked: root.bluetooth.call(deviceRow.modelData.connected ? "Disconnect"
                                : deviceRow.modelData.paired ? "Connect" : "Pair", [deviceRow.modelData.address])
                        }
                        ToolButton {
                            objectName: "deviceMore"
                            checkable: true
                            checked: deviceRow.open
                            icon.source: "qrc:/pane/icons/configure.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Details")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onToggled: root.openAddress = checked ? deviceRow.modelData.address : ""
                        }
                    }
                }
                Kirigami.FormLayout {
                    objectName: "deviceDetails"
                    visible: deviceRow.open
                    Layout.fillWidth: true
                    Label {
                        Kirigami.FormData.label: qsTr("Address:")
                        text: deviceRow.modelData.address
                    }
                    Label {
                        Kirigami.FormData.label: qsTr("Type:")
                        text: deviceRow.modelData.type || ""
                    }
                    RowLayout {
                        Kirigami.FormData.label: qsTr("Name:")
                        TextField {
                            id: nameField
                            objectName: "deviceName"
                            text: deviceRow.modelData.name
                            onAccepted: renameDevice.clicked()
                        }
                        ToolButton {
                            id: renameDevice
                            objectName: "deviceRename"
                            enabled: nameField.text.trim() !== "" && nameField.text !== deviceRow.modelData.name
                            icon.source: "qrc:/pane/icons/edit-rename.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Rename")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onClicked: root.bluetooth.call("SetDeviceName", [deviceRow.modelData.address, nameField.text.trim()])
                        }
                    }
                    CheckBox {
                        objectName: "deviceTrusted"
                        Kirigami.FormData.label: qsTr("Trusted (connects without asking):")
                        checked: deviceRow.modelData.trusted === true
                        onToggled: {
                            root.bluetooth.call("SetTrusted", [deviceRow.modelData.address, checked])
                            checked = Qt.binding(() => deviceRow.modelData.trusted === true)
                        }
                    }
                    CheckBox {
                        objectName: "deviceBlocked"
                        Kirigami.FormData.label: qsTr("Blocked:")
                        checked: deviceRow.modelData.blocked === true
                        onToggled: {
                            root.bluetooth.call("SetBlocked", [deviceRow.modelData.address, checked])
                            checked = Qt.binding(() => deviceRow.modelData.blocked === true)
                        }
                    }
                    Button {
                        objectName: "deviceForget"
                        visible: deviceRow.modelData.paired
                        icon.source: "qrc:/pane/icons/edit-delete-remove.svg"
                        text: qsTr("Forget")
                        onClicked: {
                            root.openAddress = ""
                            root.bluetooth.call("Forget", [deviceRow.modelData.address])
                        }
                    }
                }
            }
        }
    }
}
