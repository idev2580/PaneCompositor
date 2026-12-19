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

    function reload() {
        wifiAvailable = network.call("GetWifiAvailable") === true
        wifiEnabled = network.call("GetWifiEnabled") === true
        scanning = network.call("GetScanning") === true
        connections = network.call("GetConnections") || []
        networks = network.call("GetNetworks") || []
        // The connection being edited was deleted elsewhere.
        if (editUuid !== "" && !connections.some(each => each.uuid === editUuid))
            editUuid = ""
    }
    function edit(uuid) {
        newNetwork = null
        editUuid = uuid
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
        return type === "wifi" ? "qrc:/pane/icons/network-wireless-100.svg"
            : type === "ethernet" ? "qrc:/pane/icons/network-connect.svg"
            : "qrc:/pane/icons/configure.svg"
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
                Switch {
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
                visible: root.connections.length === 0
                text: qsTr("No saved connections.")
            }
            Repeater {
                objectName: "savedConnections"
                model: root.connections
                delegate: ItemDelegate {
                    id: savedRow
                    required property var modelData
                    objectName: "connection-" + modelData.uuid
                    Layout.fillWidth: true
                    onClicked: root.edit(modelData.uuid)
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            source: root.typeIcon(savedRow.modelData.type)
                            sourceSize: Qt.size(22, 22)
                            color: savedRow.palette.text
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: savedRow.modelData.state === "connected"
                                text: savedRow.modelData.name
                            }
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                visible: text !== ""
                                text: [root.stateText(savedRow.modelData.state),
                                       savedRow.modelData.allUsers ? "" : qsTr("This user only")]
                                    .filter(each => each !== "").join(" \u00B7 ")
                            }
                        }
                        ToolButton {
                            objectName: "connectionToggle"
                            icon.source: savedRow.modelData.state === "connected"
                                ? "qrc:/pane/icons/network-disconnect.svg" : "qrc:/pane/icons/network-connect.svg"
                            display: AbstractButton.IconOnly
                            text: savedRow.modelData.state === "connected" ? qsTr("Disconnect") : qsTr("Connect")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onClicked: root.network.call(savedRow.modelData.state === "connected"
                                ? "DeactivateConnection" : "ActivateConnection", [savedRow.modelData.uuid])
                        }
                        ToolButton {
                            icon.source: "qrc:/pane/icons/document-edit.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Edit")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onClicked: root.edit(savedRow.modelData.uuid)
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
                    ToolButton {
                        id: rescan
                        objectName: "networkRescan"
                        anchors.fill: parent
                        visible: !root.scanning
                        icon.source: "qrc:/pane/icons/view-refresh.svg"
                        display: AbstractButton.IconOnly
                        text: qsTr("Scan for networks")
                        ToolTip.visible: hovered
                        ToolTip.text: text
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
                model: root.wifiEnabled ? root.networks.filter(each => !each.known) : []
                delegate: ItemDelegate {
                    id: newRow
                    required property var modelData
                    objectName: "newNetwork-" + modelData.ssid
                    Layout.fillWidth: true
                    onClicked: root.add(modelData)
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing
                        IconImage {
                            readonly property int bucket: newRow.modelData.strength >= 90 ? 100
                                : newRow.modelData.strength >= 70 ? 80 : newRow.modelData.strength >= 50 ? 60
                                : newRow.modelData.strength >= 30 ? 40 : newRow.modelData.strength >= 10 ? 20 : 0
                            source: "qrc:/pane/icons/network-wireless-" + bucket
                                + (newRow.modelData.secured ? "-locked" : "") + ".svg"
                            sourceSize: Qt.size(22, 22)
                            color: newRow.palette.text
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: newRow.modelData.ssid
                        }
                        ToolButton {
                            icon.source: "qrc:/pane/icons/list-add.svg"
                            display: AbstractButton.IconOnly
                            text: qsTr("Add")
                            ToolTip.visible: hovered
                            ToolTip.text: text
                            onClicked: root.add(newRow.modelData)
                        }
                    }
                }
            }
            Button {
                objectName: "addHiddenNetwork"
                visible: root.wifiAvailable
                icon.source: "qrc:/pane/icons/list-add.svg"
                text: qsTr("Add Hidden Network\u2026")
                onClicked: root.add({ssid: "", hidden: true, secured: true, needsPassword: true, passwordKind: "psk", enterprise: false})
            }
        }
    }
}
