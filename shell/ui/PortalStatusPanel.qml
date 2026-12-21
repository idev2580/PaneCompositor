// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    title: qsTr("Active Sharing & Remote Control")
    required property var portalStatus
    width: Math.min(420, Screen.width)
    height: Math.min(360, Math.max(160, content.implicitHeight + 32))

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Active Sharing & Remote Control")
                font.bold: true
                Layout.fillWidth: true
            }
            Button {
                objectName: "stopAllPortalButton"
                visible: panel.portalStatus !== null && panel.portalStatus.activeCount > 0
                text: qsTr("Stop All")
                onClicked: {
                    panel.portalStatus.stopAll()
                    panel.hide()
                }
            }
            Button {
                text: qsTr("Close")
                onClicked: panel.hide()
            }
        }

        Label {
            visible: panel.portalStatus === null || panel.portalStatus.activeCount === 0
            color: Theme.textSecondary
            text: qsTr("No active screen sharing or remote control sessions")
        }

        ListView {
            objectName: "portalSessionsList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: panel.portalStatus ? panel.portalStatus.sessions : []
            clip: true
            spacing: 6
            delegate: Rectangle {
                id: sessionRow
                required property var modelData
                width: ListView.view ? ListView.view.width : 360
                height: row.implicitHeight + 16
                radius: 8
                color: Theme.surface

                RowLayout {
                    id: row
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: sessionRow.modelData.app_id && sessionRow.modelData.app_id !== ""
                                ? sessionRow.modelData.app_id
                                : qsTr("Application")
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            text: {
                                const parts = []
                                if (sessionRow.modelData.screencast) parts.push(qsTr("Screen sharing"))
                                if (sessionRow.modelData.remote_desktop) parts.push(qsTr("Remote control"))
                                return parts.join(" · ")
                            }
                        }
                    }

                    Button {
                        text: qsTr("Stop")
                        onClicked: panel.portalStatus.stopSession(sessionRow.modelData.id)
                    }
                }
            }
        }
    }
}
