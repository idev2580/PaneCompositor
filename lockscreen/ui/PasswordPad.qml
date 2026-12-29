// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0
import "KeyLayout.js" as KeyLayout

Column {
    id: pad
    signal typed(string character)
    signal erase()
    signal submit()
    property bool shifted: false
    spacing: 5

    // Share the OSK layout, but keep credentials inside the lock surface.
    readonly property var rows: [KeyLayout.row1Normal, KeyLayout.row2Keys,
                                 KeyLayout.row3Keys, KeyLayout.row4Keys]

    function reset() { shifted = false }

    component Key: AbstractButton {
        id: button
        focusPolicy: Qt.NoFocus
        down: pressed || area.pressed
        ClickArea { id: area; anchors.fill: parent; target: button }
        implicitWidth: (pad.width - 60) / 13
        implicitHeight: 46
        background: Rectangle {
            radius: 8
            color: button.down ? Theme.surfacePressed : button.hovered ? Theme.surfaceHover : Theme.surface
            border.width: 1
            border.color: Theme.tileBorder
        }
        contentItem: Text {
            text: button.text
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: 19
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Repeater {
        model: pad.rows
        Row {
            required property var modelData
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 5
            Repeater {
                model: parent.modelData
                Key {
                    required property var modelData
                    objectName: "key" + modelData.label
                    text: pad.shifted ? modelData.shifted : modelData.label
                    onClicked: {
                        pad.typed(text)
                        pad.shifted = false
                    }
                }
            }
        }
    }
    Row {
        spacing: 5
        readonly property real unit: (pad.width - 15) / 10
        Key {
            objectName: "shift"
            width: parent.unit * 1.7
            text: pad.shifted ? "⇧ •" : "⇧"
            onClicked: pad.shifted = !pad.shifted
        }
        Key {
            objectName: "space"
            width: parent.unit * 4.8
            text: "␣"
            onClicked: pad.typed(" ")
        }
        IconKey {
            objectName: "erase"
            width: parent.unit * 1.7
            height: 46
            iconSource: Qt.resolvedUrl("icons/backspace.svg")
            onClicked: pad.erase()
        }
        IconKey {
            objectName: "enter"
            width: parent.unit * 1.8
            height: 46
            iconSource: Qt.resolvedUrl("icons/go-next.svg")
            iconColor: Theme.textOnAccent
            fill: Theme.accent
            fillHover: Theme.accentHover
            fillDown: Theme.accentPressed
            borderWidth: 0
            onClicked: pad.submit()
        }
    }
}
