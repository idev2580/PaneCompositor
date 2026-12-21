// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    title: qsTr("Active windows")
    required property var applications
    required property var windows
    property string appId: ""
    property string previousAppId: ""
    width: Math.min(480, Screen.width)
    height: Math.min(480, Screen.height - barHeight)
    readonly property var entries: windows.windows.filter(function(window) {
        return panel.appId === "" || window.appId.toLowerCase().replace(/\.desktop$/, "") === panel.appId.toLowerCase().replace(/\.desktop$/, "")
    })
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Active windows"); Layout.fillWidth: true; font.bold: true }
            Button { text: qsTr("Close"); onClicked: panel.hide() }
        }
        Label {
            visible: panel.entries.length === 0
            text: panel.windows.available ? qsTr("No open windows") : qsTr("Window list unavailable")
        }
        ListView {
            objectName: "windowList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: panel.entries
            clip: true
            spacing: 4
            ScrollBar.vertical: ScrollBar { }
            delegate: WindowListEntry {
                applications: panel.applications
                windows: panel.windows
                onChosen: { panel.windows.activate(modelData.id); panel.hide() }
                onDismissRequested: panel.hide()
            }
        }
    }
}
