// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Flow {
    id: chips
    required property var applications
    spacing: 8
    readonly property var categoryNames: ({
        AudioVideo: qsTr("Audio & Video"), Development: qsTr("Development"),
        Education: qsTr("Education"), Game: qsTr("Games"), Graphics: qsTr("Graphics"),
        Network: qsTr("Internet"), Office: qsTr("Office"), Science: qsTr("Science"),
        Settings: qsTr("Settings"), System: qsTr("System"), Utility: qsTr("Utilities")
    })
    readonly property var options: {
        let values = [""]
        for (let i = 0; i < applications.categories.length; ++i) values.push(applications.categories[i])
        return values
    }
    ButtonGroup { id: categories }
    Repeater {
        model: chips.options
        Button {
            id: chip
            required property string modelData
            objectName: "categoryChip-" + modelData
            text: modelData === "" ? qsTr("All") : chips.categoryNames[modelData] || modelData
            checkable: true
            checked: chips.applications.category === modelData
            ButtonGroup.group: categories
            leftPadding: 16
            rightPadding: 16
            topPadding: 8
            bottomPadding: 8
            onClicked: chips.applications.category = modelData
            palette.buttonText: checked ? Theme.textOnAccent : Theme.text
            background: Rectangle {
                radius: height / 2
                color: chip.checked ? Theme.accent : chip.hovered ? Theme.surfaceHover : Theme.surface
                border.color: chip.visualFocus ? Theme.focusRing : Theme.tileBorder
                border.width: chip.visualFocus ? 2 : 1
            }
        }
    }
}
