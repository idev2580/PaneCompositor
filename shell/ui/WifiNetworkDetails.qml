// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Wi-Fi page: details of a saved network and what can be done with it.
ColumnLayout {
    id: detailsBox
    // The WifiPage and the network row (WifiPage networks row).
    required property var page
    required property var row
    spacing: 4
    // Read once when opened, and again when the row changes state.
    property var info: ({})
    function refresh() { info = row.active && row.uuid ? detailsBox.page.network.details(row.uuid) : ({}) }
    // Read when created and when the row changes afterwards.
    property bool ready: false
    Component.onCompleted: { ready = true; refresh() }
    onRowChanged: if (ready) refresh()
    GridLayout {
        columns: 2
        columnSpacing: 12
        rowSpacing: 2
        visible: detailsBox.row.active && detailsBox.info.state !== undefined
        Layout.fillWidth: true
        Label { text: qsTr("Signal"); font.pixelSize: 12 }
        Label { text: qsTr("%1%").arg(detailsBox.row.strength); font.pixelSize: 12 }
        Label { text: qsTr("Security"); font.pixelSize: 12 }
        Label { text: detailsBox.info.security || ""; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
        Label { text: qsTr("Frequency"); font.pixelSize: 12 }
        Label {
            font.pixelSize: 12
            text: detailsBox.info.frequency ? qsTr("%1 GHz").arg((detailsBox.info.frequency / 1000).toFixed(1)) : ""
        }
        Label { text: qsTr("Speed"); font.pixelSize: 12 }
        Label {
            font.pixelSize: 12
            text: detailsBox.info.bitrate ? qsTr("%1 Mbit/s").arg(Math.round(detailsBox.info.bitrate / 1000)) : ""
        }
        Label { text: qsTr("IPv4"); font.pixelSize: 12 }
        Label {
            objectName: "networkIpv4"
            font.pixelSize: 12
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: (detailsBox.info.ipv4Addresses || []).join("\n")
        }
        Label { text: qsTr("IPv6"); font.pixelSize: 12 }
        Label {
            font.pixelSize: 12
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
            text: (detailsBox.info.ipv6Addresses || []).join("\n")
        }
    }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        ShellButton {
            objectName: "networkDisconnect"
            visible: detailsBox.row.active
            icon.source: "qrc:/pane/icons/link_off.svg"
            text: qsTr("Disconnect")
            onClicked: {
                detailsBox.page.network.disconnectNetwork()
                detailsBox.page.expandedSsid = ""
            }
        }
        ShellButton {
            objectName: "networkForget"
            icon.source: "qrc:/pane/icons/delete.svg"
            text: qsTr("Forget")
            onClicked: {
                detailsBox.page.network.forget(detailsBox.row.uuid)
                detailsBox.page.expandedSsid = ""
            }
        }
        ShellButton {
            objectName: "networkSettings"
            icon.source: "qrc:/pane/icons/edit.svg"
            text: qsTr("Edit")
            onClicked: detailsBox.page.openSettings(detailsBox.row.uuid, detailsBox.row.ssid)
        }
    }
}
