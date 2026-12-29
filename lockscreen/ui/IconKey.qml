// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import Pane.Input 1.0

// A button showing an icon (and an optional label beside it). Every lock
// screen button has an icon (requirement 10 rule).
AbstractButton {
    id: button
    required property url iconSource
    property int iconSize: 24
    property color iconColor: Theme.text
    property color labelColor: Theme.text
    property color fill: Theme.surface
    property color fillHover: Theme.surfaceHover
    property color fillDown: Theme.surfacePressed
    property color borderColor: Theme.tileBorder
    property int borderWidth: 1
    property real cornerRadius: 8
    focusPolicy: Qt.NoFocus
    down: pressed || area.pressed
    signal pointerChanged(bool held, bool leftMouse)
    ClickArea {
        id: area
        anchors.fill: parent
        target: button
        onPressedChanged: button.pointerChanged(pressed, mousePressed)
    }
    padding: 6
    background: Rectangle {
        radius: button.cornerRadius
        color: button.down ? button.fillDown : button.hovered ? button.fillHover : button.fill
        border.width: button.borderWidth
        border.color: button.borderColor
        opacity: button.enabled ? 1 : 0.5
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            IconImage {
                anchors.verticalCenter: parent.verticalCenter
                source: button.iconSource
                sourceSize.width: button.iconSize
                sourceSize.height: button.iconSize
                color: button.iconColor
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: button.text.length > 0
                text: button.text
                color: button.labelColor
                font.pixelSize: 15
            }
        }
    }
}
