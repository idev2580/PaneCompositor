// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Received notifications, newest first, below the quick controls inside
// ControlPanel's unified scroll area (docs/design/ControlPanel.md D49).
// Each one can be closed, or all at once.
ColumnLayout {
    id: notificationList
    // NotificationServer: list (rows {id, appName, summary, body}),
    // count, dismiss(id), dismissAll().
    required property var notifications
    spacing: 8
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Notifications"); font.bold: true; Layout.fillWidth: true }
        ShellButton {
            filled: true
            objectName: "clearNotifications"
            // A broom, as the user asked for Clear All.
            icon.source: "qrc:/pane/icons/cleaning_services.svg"
            display: AbstractButton.IconOnly
            text: qsTr("Clear All")
            ShellToolTip {}
            flat: true
            // Disabled rather than hidden, so the header keeps its height.
            enabled: notificationList.notifications.count > 0
            onClicked: notificationList.notifications.dismissAll()
        }
    }
    Label {
        objectName: "noNotifications"
        visible: notificationList.notifications.count === 0
        text: qsTr("No notifications")
        color: Theme.textSecondary
    }
    // Non-scrolling column so notifications expand to their full height and
    // scroll together with the quick controls above.
    Column {
        id: entries
        objectName: "notificationEntries"
        Layout.fillWidth: true
        spacing: 6
        readonly property int count: entryRepeater.count
        function itemAtIndex(index) { return entryRepeater.itemAt(index) }
        Repeater {
            id: entryRepeater
            model: notificationList.notifications.list
            delegate: Frame {
                id: entry
                background: Rectangle {
                    color: "transparent"
                    border.color: Theme.border
                    radius: Theme.controlRadius
                }
                required property var modelData
                width: entries.width
                RowLayout {
                    anchors.fill: parent
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: entry.modelData.appName ?? ""
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.pixelSize: 11
                            color: Theme.textSecondary
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: entry.modelData.summary ?? ""
                            textFormat: Text.PlainText
                            font.bold: true
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        // Plain text: the server removes markup (no body-markup).
                        Label {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: entry.modelData.body ?? ""
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            maximumLineCount: 4
                            elide: Text.ElideRight
                        }
                    }
                    ShellToolButton {
                        filled: true
                        objectName: "dismissNotification"
                        Layout.alignment: Qt.AlignTop
                        icon.source: "qrc:/pane/icons/close.svg"
                        display: AbstractButton.IconOnly
                        text: qsTr("Close")
                        onClicked: notificationList.notifications.dismiss(entry.modelData.id)
                    }
                }
            }
        }
    }
}
