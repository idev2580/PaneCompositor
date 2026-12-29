// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Display category page. Canvas and form side by side when there is
// room, stacked in a column otherwise (narrow window).
Kirigami.Page {
    id: root

    required property var displayClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Display Settings")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    readonly property bool stacked: width < 640

    RowLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.largeSpacing
        visible: !root.stacked

        MonitorCanvas {
            objectName: "monitorCanvas"
            Layout.fillWidth: true
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
        MonitorForm {
            objectName: "monitorForm"
            Layout.preferredWidth: 320
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.largeSpacing
        visible: root.stacked

        MonitorCanvas {
            objectName: "narrowMonitorCanvas"
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            displayClient: root.displayClient
        }
        MonitorForm {
            objectName: "narrowMonitorForm"
            Layout.fillWidth: true
            Layout.fillHeight: true
            displayClient: root.displayClient
        }
    }
}
