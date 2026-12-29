// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Network settings: the Wi-Fi switch, every saved connection (Wi-Fi and
// wired, including the ones Plasma saved) and the Wi-Fi networks in range
// that have no saved connection yet. Choosing a connection, or adding a
// network, shows ConnectionEditor in place of the lists.
// Daemon methods: docs/controls/QuickControlsDbus.md (Network).
Kirigami.ScrollablePage {
    id: root

    // DaemonObject for /org/pane/Settings/Network.
    required property var network
    property bool showBack: false
    signal backClicked

    // Saved connection being edited ("" when none).
    property string editUuid: ""
    // Wi-Fi network row being added as a new connection (null when none).
    property var newNetwork: null
    readonly property bool editing: editUuid !== "" || newNetwork !== null

    property bool wifiAvailable: false
    property bool wifiEnabled: false
    property bool scanning: false
    property var connections: []
    property var networks: []
    // The lists' models hold only the keys, and change only when a row
    // comes or goes, so a reload does not rebuild rows under the pointer;
    // each row reads its values from connections / networks.
    property var connectionKeys: []
    property var newNetworkKeys: []

    function setIfChanged(name, value) {
        if (JSON.stringify(root[name]) !== JSON.stringify(value))
            root[name] = value
    }
    function connectionOf(uuid) {
        return connections.find(each => each.uuid === uuid) || ({})
    }
    function networkOf(ssid) {
        return networks.find(each => each.ssid === ssid) || ({})
    }
    function reload() {
        wifiAvailable = network.call("GetWifiAvailable") === true
        wifiEnabled = network.call("GetWifiEnabled") === true
        scanning = network.call("GetScanning") === true
        setIfChanged("connections", network.call("GetConnections") || [])
        setIfChanged("networks", network.call("GetNetworks") || [])
        setIfChanged("connectionKeys", connections.map(each => each.uuid))
        setIfChanged("newNetworkKeys", networks.filter(each => !each.known).map(each => each.ssid))
        // The connection being edited was deleted elsewhere.
        if (editUuid !== "" && !connections.some(each => each.uuid === editUuid))
            editUuid = ""
    }
    function edit(uuid) {
        // editing stays true throughout, so the editor is not rebuilt.
        editUuid = uuid
        newNetwork = null
    }
    function add(row) {
        editUuid = ""
        newNetwork = row
    }
    function closeEditor() {
        editUuid = ""
        newNetwork = null
    }
    function typeIcon(type) {
        return type === "wifi" ? "qrc:/pane/icons/wifi.svg"
            : type === "ethernet" ? "qrc:/pane/icons/lan.svg"
            : "qrc:/pane/icons/settings.svg"
    }
    function stateText(state) {
        return state === "connected" ? qsTr("Connected")
            : state === "connecting" ? qsTr("Connecting\u2026")
            : ""
    }

    title: qsTr("Network")
    titleDelegate: DetailTitle {
        text: root.editing ? (root.newNetwork ? qsTr("New Connection") : qsTr("Edit Connection")) : root.title
        // The editor's back button returns to the lists in every window size.
        showBack: root.showBack || root.editing
        onBackRequested: root.editing ? root.closeEditor() : root.backClicked()
    }

    Component.onCompleted: {
        reload()
        if (wifiEnabled)
            network.call("RequestScan")
    }
    Connections {
        target: root.network
        function onDaemonSignal(name, args) {
            if (name === "ConnectionUpdateFinished")
                return // ConnectionEditor handles it
            root.reload()
        }
        function onRestarted() { root.reload() }
    }
    // Rescans while the page is open, as the control panel does.
    Timer {
        interval: 10200
        repeat: true
        running: root.visible && root.wifiEnabled && !root.editing
        onTriggered: root.network.call("RequestScan")
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Loader {
            objectName: "connectionEditorLoader"
            Layout.fillWidth: true
            active: root.editing
            visible: active
            sourceComponent: ConnectionEditor {
                network: root.network
                uuid: root.editUuid
                newNetwork: root.newNetwork
                onClosed: root.closeEditor()
                onAdded: uuid => root.edit(uuid)
            }
        }

        ColumnLayout {
            visible: !root.editing
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            Label {
                visible: !root.network.available
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Settings daemon unavailable.")
            }
            RowLayout {
                Layout.fillWidth: true
                Kirigami.Heading { level: 3; text: qsTr("Wi-Fi"); Layout.fillWidth: true }
                SettingsSwitch {
                    objectName: "networkWifiSwitch"
                    enabled: root.wifiAvailable
                    checked: root.wifiAvailable && root.wifiEnabled
                    onToggled: {
                        root.network.call("SetWifiEnabled", [checked])
                        root.reload()
                        checked = Qt.binding(() => root.wifiAvailable && root.wifiEnabled)
                    }
                }
            }
            Label {
                visible: !root.wifiAvailable && root.network.available
                text: qsTr("No Wi-Fi device.")
            }

            Kirigami.Heading { level: 3; text: qsTr("Saved Connections") }
            Label {
                visible: root.connectionKeys.length === 0
                text: qsTr("No saved connections.")
            }
            Repeater {
                objectName: "savedConnections"
                model: root.connectionKeys
                delegate: ShellItemDelegate {
                    id: savedRow
                    required property string modelData
                    readonly property var row: root.connectionOf(modelData)
                    objectName: "connection-" + modelData
                    Layout.fillWidth: true
                    onClicked: root.edit(modelData)
                    contentItem: RowLayout {
                        z: 1 // The two child actions take priority over the row.
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            source: root.typeIcon(savedRow.row.type)
                            sourceSize: Qt.size(22, 22)
                            color: savedRow.palette.text
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: savedRow.row.state === "connected"
                                text: savedRow.row.name
                            }
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                visible: text !== ""
                                text: [root.stateText(savedRow.row.state),
                                       savedRow.row.allUsers ? "" : qsTr("This user only")]
                                    .filter(each => each !== "").join(" \u00B7 ")
                            }
                        }
                        ShellToolButton {
                            objectName: "connectionToggle"
                            icon.source: savedRow.row.state === "connected"
                                ? "qrc:/pane/icons/link_off.svg" : "qrc:/pane/icons/link.svg"
                            display: AbstractButton.IconOnly
                            text: savedRow.row.state === "connected" ? qsTr("Disconnect") : qsTr("Connect")
                            SettingsHint {}
                            onClicked: root.network.call(savedRow.row.state === "connected"
                                ? "DeactivateConnection" : "ActivateConnection", [savedRow.row.uuid])
                        }
                        ShellToolButton {
                            objectName: "connectionEdit"
                            icon.source: "qrc:/pane/icons/edit.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Edit")
                            SettingsHint {}
                            onClicked: root.edit(savedRow.row.uuid)
                        }
                    }
                }
            }

            RowLayout {
                visible: root.wifiEnabled
                Layout.fillWidth: true
                Kirigami.Heading { level: 3; text: qsTr("Other Wi-Fi Networks"); Layout.fillWidth: true }
                Item {
                    implicitWidth: rescan.implicitWidth
                    implicitHeight: rescan.implicitHeight
                    ShellToolButton {
                        id: rescan
                        objectName: "networkRescan"
                        anchors.fill: parent
                        visible: !root.scanning
                        icon.source: "qrc:/pane/icons/refresh.svg"
                        display: AbstractButton.IconOnly
                        text: qsTr("Scan for networks")
                        SettingsHint {}
                        onClicked: root.network.call("RequestScan")
                    }
                    BusyIndicator {
                        objectName: "networkScanBusy"
                        anchors.centerIn: parent
                        width: rescan.implicitHeight
                        height: rescan.implicitHeight
                        visible: root.scanning
                        running: visible
                    }
                }
            }
            Repeater {
                objectName: "newNetworks"
                model: root.wifiEnabled ? root.newNetworkKeys : []
                delegate: ShellItemDelegate {
                    id: newRow
                    required property string modelData
                    readonly property var row: root.networkOf(modelData)
                    objectName: "newNetwork-" + modelData
                    Layout.fillWidth: true
                    onClicked: root.add(row)
                    contentItem: RowLayout {
                        z: 1
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            source: "qrc:/pane/icons/" + (newRow.row.strength >= 80 ? "signal_wifi_4_bar"
                                : newRow.row.strength >= 60 ? "network_wifi_3_bar" : newRow.row.strength >= 40 ? "network_wifi_2_bar"
                                : newRow.row.strength >= 20 ? "network_wifi_1_bar" : "signal_wifi_0_bar") + ".svg"
                            sourceSize: Qt.size(22, 22)
                            color: newRow.palette.text
                            IconImage {
                                visible: newRow.row.secured === true
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                source: "qrc:/pane/icons/lock.svg"
                                sourceSize: Qt.size(11, 11)
                                color: newRow.palette.text
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: newRow.row.ssid
                        }
                        ShellToolButton {
                            objectName: "newNetworkAdd"
                            icon.source: "qrc:/pane/icons/add.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Add")
                            SettingsHint {}
                            onClicked: root.add(newRow.row)
                        }
                    }
                }
            }
            ShellButton {
                objectName: "addHiddenNetwork"
                visible: root.wifiAvailable
                icon.source: "qrc:/pane/icons/add.svg"
                text: qsTr("Add Hidden Network\u2026")
                onClicked: root.add({ssid: "", hidden: true, secured: true, needsPassword: true, passwordKind: "psk", enterprise: false})
            }
        }
    }
}
