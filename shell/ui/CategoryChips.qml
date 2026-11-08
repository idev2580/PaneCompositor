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
            palette.buttonText: checked ? "#102d48" : "#f3f8ff"
            background: Rectangle {
                radius: height / 2
                color: chip.checked ? "#b0e1ff" : chip.hovered ? "#365c78" : "#24465f"
                border.color: chip.visualFocus ? "#ffffff" : "#6096b4ce"
                border.width: chip.visualFocus ? 2 : 1
            }
        }
    }
}
