// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0

// A tap anywhere on the strip opposite the bar closes the launcher.
ClickArea {
    id: zone
    signal dismissed()
    onClicked: button => { if (button === Qt.LeftButton) zone.dismissed() }
    objectName: "launcherExitZone"
    required property bool sheetAbove
    HoverHandler { id: hover }
    activeFocusOnTab: true
    Keys.onReturnPressed: dismissed()
    Keys.onEnterPressed: dismissed()
    Keys.onSpacePressed: dismissed()

    Rectangle {
        objectName: "launcherExitZoneBackground"
        anchors.fill: parent
        color: zone.enabled && zone.pressed ? Theme.accentPressed
             : zone.enabled && hover.hovered ? Theme.accentHover
             : Theme.launcherExitBackground
    }
    Rectangle {
        objectName: "launcherExitSeparator"
        width: parent.width
        height: 1
        y: zone.sheetAbove ? 0 : parent.height - height
        color: Theme.tileBorder
    }
    Rectangle {
        anchors.centerIn: caption
        width: caption.width + 32
        height: caption.height + 16
        color: "transparent"
        radius: Theme.controlRadius
        border.color: Theme.textOnAccent
        border.width: 2
        visible: zone.enabled && zone.activeFocus
    }
    Row {
        id: caption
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
                    color: Theme.textOnAccent
                    rotation: modelData
                    antialiasing: true
                }
            }
        }
        Text {
            objectName: "launcherExitLabel"
            text: qsTr("Close")
            font.pixelSize: 16
            color: Theme.textOnAccent
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
