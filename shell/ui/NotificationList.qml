// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Received notifications, newest first, in the space below the quick
// controls: the control panel doubles as the notification center
// (docs/design/ControlPanel.md D49). Each one can be closed, or all at once.
ColumnLayout {
    id: notificationList
    // NotificationServer: list (rows {id, appName, summary, body}),
    // count, dismiss(id), dismissAll().
    required property var notifications
    spacing: 8
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Notifications"); font.bold: true; Layout.fillWidth: true }
        Button {
            objectName: "clearNotifications"
            // A broom, as the user asked for Clear All.
            icon.source: "qrc:/pane/icons/cleaning_services.svg"
            display: AbstractButton.IconOnly
            text: qsTr("Clear All")
            ToolTip.visible: hovered
            ToolTip.text: text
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
    ListView {
        id: entries
        objectName: "notificationEntries"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 6
        model: notificationList.notifications.list
        // Always shown while entries are below the fold: the Basic style
        // hides an AsNeeded bar shortly after the last interaction, which
        // leaves no sign that more notifications are below.
        ScrollBar.vertical: ScrollBar {
            id: scrollBar
            policy: entries.contentHeight > entries.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
        }
        delegate: Frame {
            id: entry
            required property var modelData
            // Leaves room for the scroll bar, which would cover the close button.
            width: ListView.view.width - scrollBar.width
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
                ToolButton {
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
