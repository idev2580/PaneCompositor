pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Row {
    id: tabs
    objectName: "launcherTabs"
    required property int currentTab
    signal tabSelected(int tab)
    spacing: 8
    ButtonGroup { id: selection }
    Repeater {
        model: [qsTr("Favorites"), qsTr("All apps")]
        Button {
            id: chip
            required property string modelData
            required property int index
            objectName: "launcherTab-" + index
            text: modelData
            checkable: true
            checked: tabs.currentTab === index
            ButtonGroup.group: selection
            leftPadding: 20
            rightPadding: 20
            topPadding: 10
            bottomPadding: 10
            palette.buttonText: checked ? "#102d48" : "#f3f8ff"
            background: Rectangle {
                radius: height / 2
                color: chip.checked ? "#b0e1ff" : chip.hovered ? "#365c78" : "#24465f"
                border.color: chip.visualFocus ? "#ffffff" : "#6096b4ce"
                border.width: chip.visualFocus ? 2 : 1
            }
            onClicked: tabs.tabSelected(index)
        }
    }
}
