// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One row of the window list: app icon, live window state, title, and the
// four window actions. Clicking the row itself activates the window.
ShellItemDelegate {
    id: entry
    required property var modelData
    required property var applications
    required property var windows
    readonly property var app: applications.application(modelData.appId)
    readonly property string windowState: modelData.minimized ? qsTr("Minimized") : modelData.maximized ? qsTr("Maximized") : modelData.fullscreen ? qsTr("Fullscreen") : qsTr("None")
    signal chosen()
    // A maximized window fills the screen, so the list closes after it.
    signal dismissRequested()
    width: ListView.view.width
    highlighted: modelData.active
    onClicked: chosen()
    contentItem: ColumnLayout {
        z: 1 // Nested actions are above the row input area.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ShellToolButton {
                icon.name: entry.app.iconName
                icon.source: entry.app.iconSource || "icons/compositor-icon.svg"
                icon.color: "transparent"
                display: AbstractButton.IconOnly
                icon.width: 24
                icon.height: 24
                flat: true
                enabled: false
                palette.disabled.buttonText: Theme.text
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                Accessible.ignored: true
            }
            Label {
                objectName: "windowState"
                text: entry.windowState
                font.pixelSize: 12
                color: Theme.textSecondary
                Layout.preferredWidth: 72
                elide: Text.ElideRight
            }
            Label {
                text: entry.modelData.title || entry.app.name
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: entry.width >= 440 ? 4 : 2
            uniformCellWidths: true
            ShellButton {
                Layout.fillWidth: true
                objectName: "windowMinimize"
                text: qsTr("Minimize")
                onClicked: entry.windows.setMinimized(entry.modelData.id, !entry.modelData.minimized)
            }
            ShellButton {
                Layout.fillWidth: true
                objectName: "windowMaximize"
                text: qsTr("Maximize")
                onClicked: {
                    entry.windows.setMaximized(entry.modelData.id, !entry.modelData.maximized)
                    entry.dismissRequested()
                }
            }
            ShellButton {
                Layout.fillWidth: true
                objectName: "windowClose"
                text: qsTr("Close")
                onClicked: entry.windows.close(entry.modelData.id)
            }
            ShellButton {
                Layout.fillWidth: true
                objectName: "windowCenter"
                text: qsTr("Goto Center")
                onClicked: entry.windows.centerWindow(entry.modelData.id)
            }
        }
    }
}
