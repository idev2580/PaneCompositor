// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

// A button showing an icon (and an optional label beside it). Every lock
// screen button has an icon (requirement 10 rule).
AbstractButton {
    id: button
    required property url iconSource
    property int iconSize: 24
    property color fill: "#24465f"
    property color fillDown: "#357fa6"
    property real cornerRadius: 6
    focusPolicy: Qt.NoFocus
    padding: 6
    background: Rectangle {
        radius: button.cornerRadius
        color: button.down ? button.fillDown : button.fill
        opacity: button.enabled ? 1 : 0.5
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Image {
                anchors.verticalCenter: parent.verticalCenter
                source: button.iconSource
                sourceSize.width: button.iconSize
                sourceSize.height: button.iconSize
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: button.text.length > 0
                text: button.text
                color: "#d8ebfa"
                font.pixelSize: 15
            }
        }
    }
}
