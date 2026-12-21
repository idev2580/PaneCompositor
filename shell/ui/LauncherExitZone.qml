// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// A tap anywhere on the strip opposite the bar closes the launcher.
// DismissArea ignores swipes.
DismissArea {
    id: zone
    objectName: "launcherExitZone"
    // Side the sheet is on, and its corner radius: the strip colour reaches
    // under the sheet's rounded corners so nothing behind the launcher
    // shows there. Declare the zone before the sheet so the sheet covers it.
    required property bool sheetAbove
    property int sheetRadius: 0
    Rectangle {
        objectName: "launcherExitZoneBackground"
        anchors.fill: parent
        anchors.topMargin: zone.sheetAbove ? -zone.sheetRadius : 0
        anchors.bottomMargin: zone.sheetAbove ? 0 : -zone.sheetRadius
        color: "#0f1115"
    }
    Row {
        anchors.centerIn: parent
        spacing: 10
        Item {
            objectName: "launcherExitIcon"
            width: 24
            height: 24
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: [45, -45]
                Rectangle {
                    required property int modelData
                    anchors.centerIn: parent
                    width: 22
                    height: 2.5
                    radius: 1.25
                    color: "#ffffff"
                    rotation: modelData
                    antialiasing: true
                }
            }
        }
        Text {
            objectName: "launcherExitLabel"
            text: qsTr("Close")
            font.pixelSize: 16
            color: "#ffffff"
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
