// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Layouts
import Pane.Input 1.0

// Single OSK keycap supporting touch/mouse presses, optional auto-repeat
// (for Backspace and arrow keys), and active highlight for modifiers/Fn.
Rectangle {
    id: key

    required property string label
    property string secondaryLabel: ""
    property bool active: false
    property bool accented: false
    property bool repeatable: false
    property real weight: 1.0

    signal triggered()

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: weight * 48
    Layout.minimumWidth: 20
    radius: 8
    border.width: 1
    border.color: active ? Theme.accent : Theme.tileBorder
    color: pressArea.pressed || touch.pressed
        ? (active || accented ? Theme.accentPressed : Theme.surfacePressed)
        : (active ? Theme.accent
            : (accented ? (pressArea.containsMouse ? Theme.surfacePressed : Theme.surfaceHover)
                : (pressArea.containsMouse ? Theme.surfaceHover : Theme.surface)))

    Column {
        anchors.centerIn: parent
        spacing: 1

        Text {
            visible: key.secondaryLabel !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.secondaryLabel
            font.pixelSize: 10
            color: key.active ? Theme.textOnAccent : Theme.textSecondary
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.label
            font.pixelSize: key.label.length > 2 ? 13 : 16
            font.weight: key.active || key.accented ? Font.DemiBold : Font.Medium
            color: key.active ? Theme.textOnAccent : Theme.text
        }
    }

    Timer {
        id: repeatDelay
        interval: 420
        repeat: false
        onTriggered: repeatTick.start()
    }

    Timer {
        id: repeatTick
        interval: 65
        repeat: true
        onTriggered: key.triggered()
    }

    MouseArea {
        id: pressArea
        anchors.fill: parent
        hoverEnabled: true
        onPressed: {
            key.triggered()
            if (key.repeatable) {
                repeatDelay.restart()
            }
        }
        onReleased: {
            repeatDelay.stop()
            repeatTick.stop()
        }
        onCanceled: {
            repeatDelay.stop()
            repeatTick.stop()
        }
    }

    // Only a real mouse starts the repeat timers above.
    ClickArea {
        id: touch
        anchors.fill: parent
        mode: ClickArea.TouchOnly
        onClicked: button => {
            if (button === Qt.LeftButton) key.triggered()
        }
    }
}
