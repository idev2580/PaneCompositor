// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

// The only page while the settings daemon is unreachable.
Kirigami.Page {
    id: root

    required property var displayClient

    title: qsTr("Settings")

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        text: qsTr("The settings daemon is not available.")
        explanation: qsTr("Start the compositor (it launches the daemon), then reopen Settings.")
        helpfulAction: Action {
            objectName: "retryAction"
            text: qsTr("Retry")
            onTriggered: root.displayClient.refresh()
        }
    }
}
