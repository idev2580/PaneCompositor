// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
        ShellButton {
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
            palette.buttonText: checked ? Theme.textOnAccent : Theme.text
            background: ShellButtonBackground { control: chip; implicitHeight: 0 }
            onClicked: tabs.tabSelected(index)
        }
    }
}
