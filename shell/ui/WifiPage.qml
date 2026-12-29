// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// Wi-Fi network list inside the control panel (docs/design/ControlPanel.md
// D50-D55). While the page is open the list is rescanned every 10.2 s, as
// Plasma's applet does; the refresh button turns into a spinner while a
// scan runs. Saved networks connect on a tap; new secured networks ask for
// the password in their own row. A connected or saved network opens its
// details and Disconnect / Forget / Settings buttons with the trailing
// button. When NetworkManager asks for the password of a saved network
// (one saved by Plasma, for example), the same password box asks for it.
ColumnLayout {
    id: wifiPage
    required property var network
    signal backRequested()
    // The settings application was opened; the panel gets out of its way.
    signal settingsOpened()
    spacing: 8
    // New network chosen by the user that needs a password.
    property string pendingSsid: ""
    // Password rule of pendingSsid's network: "psk", "sae" or "wep".
    property string pendingKind: ""
    // Enterprise (802.1X) network the user tapped: it needs settings
    // (EAP method, identity) that only the settings application collects.
    property string setupSsid: ""
    // Row showing its details and buttons.
    property string expandedSsid: ""
    readonly property string requestedSsid: network.passwordRequestSsid
    readonly property string passwordSsid: requestedSsid !== "" ? requestedSsid : pendingSsid
    // Row index of a network in the list, or -1. networks is a
    // KeyedListModel (or an array in the tests).
    function rowOf(ssid) {
        const rows = network.enabled ? network.networks : []
        if (Array.isArray(rows)) return rows.findIndex(each => each.ssid === ssid)
        return rows.revision >= 0 ? rows.indexOf(ssid) : -1
    }
    // NetworkManager may ask for a network that has no row (a hidden
    // one); its password box is then shown above the list.
    readonly property bool passwordSsidListed: passwordSsid !== "" && rowOf(passwordSsid) >= 0
    // The row asking for a password is scrolled into view.
    onPasswordSsidChanged: if (passwordSsidListed) Qt.callLater(() => {
        const row = rowOf(passwordSsid)
        if (row >= 0) list.positionViewAtIndex(row, ListView.Contain)
    })
    // Strength icon: Material Symbols' five Wi-Fi levels. A secured
    // network also shows the lock icon beside it.
    function strengthIcon(strength) {
        const name = strength >= 80 ? "signal_wifi_4_bar" : strength >= 60 ? "network_wifi_3_bar"
            : strength >= 40 ? "network_wifi_2_bar" : strength >= 20 ? "network_wifi_1_bar"
            : "signal_wifi_0_bar"
        return "qrc:/pane/icons/" + name + ".svg"
    }
    function openSettings(uuid, ssid) {
        if (network.openSettings(uuid, ssid)) settingsOpened()
    }
    Component.onCompleted: network.scan()
    // Plasma rescans every 10.2 s while its applet is open; the daemon
    // keeps NetworkManager's 10 s limit between scans.
    Timer {
        objectName: "wifiRescanTimer"
        interval: 10200
        repeat: true
        running: wifiPage.visible && wifiPage.network.enabled
        onTriggered: wifiPage.network.scan()
    }
    RowLayout {
        Layout.fillWidth: true
        ShellToolButton {
            filled: true
            objectName: "wifiBackButton"
            icon.source: "qrc:/pane/icons/arrow_back.svg"
            display: AbstractButton.IconOnly
            text: qsTr("Back")
            ShellToolTip {}
            onClicked: wifiPage.backRequested()
        }
        Label { text: qsTr("Wi-Fi"); font.bold: true; Layout.fillWidth: true }
        // Same place as the refresh button, so the header does not jump.
        Item {
            implicitWidth: refreshButton.implicitWidth
            implicitHeight: refreshButton.implicitHeight
            visible: wifiPage.network.enabled
            ShellToolButton {
                filled: true
                id: refreshButton
                objectName: "wifiRefreshButton"
                anchors.fill: parent
                visible: !wifiPage.network.scanning
                icon.source: "qrc:/pane/icons/refresh.svg"
                display: AbstractButton.IconOnly
                text: qsTr("Scan for networks")
                ShellToolTip {}
                onClicked: wifiPage.network.scan()
            }
            BusyIndicator {
                objectName: "wifiScanBusy"
                anchors.centerIn: parent
                width: refreshButton.implicitHeight
                height: refreshButton.implicitHeight
                visible: wifiPage.network.scanning
                running: visible
            }
        }
        ShellSwitch {
            objectName: "wifiPageSwitch"
            // Shows the daemon's state only, like the main page toggle (D31).
            checked: wifiPage.network.available && wifiPage.network.enabled
            enabled: wifiPage.network.available
            onToggled: {
                wifiPage.network.setEnabled(checked)
                checked = Qt.binding(() => wifiPage.network.available && wifiPage.network.enabled)
            }
        }
    }
    Label {
        visible: !wifiPage.network.enabled
        text: qsTr("Wi-Fi is off.")
    }
    WifiPasswordBox {
        page: wifiPage
        objectName: "wifiPasswordTop"
        visible: wifiPage.passwordSsid !== "" && !wifiPage.passwordSsidListed
        Layout.fillWidth: true
        ssid: wifiPage.passwordSsid
    }
    ListView {
        id: list
        objectName: "wifiNetworks"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 2
        model: wifiPage.network.enabled ? wifiPage.network.networks : []
        delegate: ColumnLayout {
            id: networkRow
            // Tap on the row's top line (the tests call it too).
            signal clicked()
            required property var modelData
            readonly property bool expanded: wifiPage.expandedSsid === modelData.ssid
            readonly property bool connecting: modelData.state === "connecting"
            readonly property bool showsPassword: wifiPage.passwordSsid !== ""
                && wifiPage.passwordSsid === modelData.ssid
            width: ListView.view.width
            spacing: 4
            // Only the top line is the tap target, so that taps in the
            // password box or the details do not count as row taps.
            onClicked: {
                // A tap on another network ends what the last tap started.
                wifiPage.setupSsid = ""
                wifiPage.pendingSsid = ""
                if (modelData.active) {
                    // A connected network opens its details; Disconnect is
                    // one of the buttons there.
                    wifiPage.expandedSsid = expanded ? "" : modelData.ssid
                } else if (modelData.enterprise && !modelData.known) {
                    wifiPage.setupSsid = modelData.ssid
                } else if (modelData.needsPassword && !modelData.known) {
                    wifiPage.pendingSsid = modelData.ssid
                    wifiPage.pendingKind = modelData.passwordKind || "psk"
                } else {
                    wifiPage.network.connectTo(modelData.ssid, "")
                }
            }
            ShellItemDelegate {
                id: rowButton
                Layout.fillWidth: true
                onClicked: networkRow.clicked()
                contentItem: RowLayout {
                    z: 1 // Nested actions are above the row input area.
                    spacing: 8
                    IconImage {
                        objectName: "networkStrength"
                        source: wifiPage.strengthIcon(networkRow.modelData.strength)
                        sourceSize: Qt.size(22, 22)
                        color: rowButton.palette.text
                        IconImage {
                            objectName: "networkLock"
                            visible: networkRow.modelData.secured === true
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            source: "qrc:/pane/icons/lock.svg"
                            sourceSize: Qt.size(11, 11)
                            color: rowButton.palette.text
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.bold: networkRow.modelData.active
                            text: networkRow.modelData.ssid
                        }
                        Label {
                            objectName: "networkStatus"
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            font.pixelSize: 12
                            visible: text !== ""
                            color: networkRow.modelData.error ? Theme.error : rowButton.palette.text
                            text: networkRow.modelData.state === "connected" ? qsTr("Connected")
                                : networkRow.connecting
                                    ? (wifiPage.requestedSsid === networkRow.modelData.ssid
                                        ? qsTr("Waiting for password\u2026") : qsTr("Connecting\u2026"))
                                : networkRow.modelData.error ? qsTr("Failed: %1").arg(networkRow.modelData.error)
                                : wifiPage.setupSsid === networkRow.modelData.ssid && !networkRow.modelData.known
                                    ? qsTr("Enterprise network: set it up in Settings")
                                : networkRow.modelData.known ? qsTr("Saved")
                                : ""
                        }
                    }
                    BusyIndicator {
                        objectName: "networkBusy"
                        visible: networkRow.connecting
                        running: visible
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                    }
                    ShellToolButton {
                        filled: true
                        objectName: "networkSetup"
                        visible: wifiPage.setupSsid === networkRow.modelData.ssid && !networkRow.modelData.known
                        icon.source: "qrc:/pane/icons/settings.svg"
                        display: AbstractButton.IconOnly
                        text: qsTr("Set up in Settings")
                        ShellToolTip {}
                        onClicked: wifiPage.openSettings("", networkRow.modelData.ssid)
                    }
                    ShellToolButton {
                        filled: true
                        objectName: "networkMore"
                        // Details and Forget for saved networks.
                        visible: networkRow.modelData.known
                        checkable: true
                        checked: networkRow.expanded
                        icon.source: "qrc:/pane/icons/settings.svg"
                        display: AbstractButton.IconOnly
                        text: qsTr("Details")
                        ShellToolTip {}
                        onToggled: wifiPage.expandedSsid = checked ? networkRow.modelData.ssid : ""
                    }
                }
            }
            WifiPasswordBox {
                page: wifiPage
                visible: networkRow.showsPassword
                Layout.fillWidth: true
                ssid: networkRow.modelData.ssid
            }
            Loader {
                objectName: "networkDetails"
                Layout.fillWidth: true
                active: networkRow.expanded
                visible: active
                sourceComponent: WifiNetworkDetails {
                    page: wifiPage
                    row: networkRow.modelData
                }
            }
        }
    }
    ShellButton {
        objectName: "hiddenNetworkButton"
        visible: !hiddenForm.visible
        enabled: wifiPage.network.enabled
        icon.source: "qrc:/pane/icons/add.svg"
        text: qsTr("Hidden Network\u2026")
        onClicked: hiddenForm.visible = true
    }
    HiddenNetworkForm {
        id: hiddenForm
        objectName: "hiddenNetworkForm"
        visible: false
        network: wifiPage.network
        onCloseRequested: visible = false
    }
}
