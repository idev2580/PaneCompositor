// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// The on-screen number pad of the PIN mode (mockup lock-pin.png).
Grid {
    id: pad
    signal digitPressed(string digit)
    signal backspacePressed()
    columns: 3
    spacing: 10
    Repeater {
        model: ["1", "2", "3", "4", "5", "6", "7", "8", "9"]
        PadKey {
            required property string modelData
            objectName: "padKey" + modelData
            digit: modelData
            onClicked: pad.digitPressed(digit)
        }
    }
    Item { width: 76; height: 52 }
    PadKey {
        objectName: "padKey0"
        digit: "0"
        onClicked: pad.digitPressed(digit)
    }
    IconKey {
        objectName: "padBackspace"
        width: 76
        height: 52
        cornerRadius: 26
        iconSource: Qt.resolvedUrl("icons/backspace.svg")
        iconSize: 28
        onClicked: pad.backspacePressed()
    }
}
