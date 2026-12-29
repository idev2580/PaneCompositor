// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: allApps
    required property var applications
    required property var windows
    signal launched()
    function focusSearch() { search.forceActiveFocus() }
    TextField {
        id: search
        // Selection on the main colour: the palette's highlight is the focus
        // ring colour (PanelWindow.qml).
        background: ShellFieldBackground {}
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        objectName: "launcherSearch"
        Layout.fillWidth: true
        placeholderText: qsTr("Search applications")
        onTextChanged: allApps.applications.query = text
        onAccepted: { if (allApps.applications.launch(0)) allApps.launched() }
    }
    CategoryChips {
        objectName: "appCategories"
        Layout.fillWidth: true
        applications: allApps.applications
    }
    ListView {
        id: list
        objectName: "applicationsList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: allApps.applications
        spacing: 4
        ScrollBar.vertical: ScrollBar { id: scroll }
        section.property: "section"
        section.criteria: ViewSection.FullString
        section.delegate: Label {
            required property string section
            objectName: "appSection-" + section
            width: ListView.view.width
            text: section
            font.pixelSize: 28
            font.weight: Font.Light
            color: Theme.accentText
            topPadding: 16
            bottomPadding: 8
        }
        delegate: AppListEntry {
            required property string name
            required property string iconName
            required property string iconSource
            required property string appId
            required property bool favorite
            required property string description
            // Description wrapping changes row height and therefore scroll.size.
            // Reserve the gutter independently of whether scrolling is needed.
            width: Math.max(0, ListView.view.width - scroll.width)
            app: ({name: name, iconName: iconName, iconSource: iconSource, appId: appId, favorite: favorite, description: description})
            applications: allApps.applications
            windows: allApps.windows
            onLaunched: allApps.launched()
        }
        Label { anchors.centerIn: parent; visible: list.count === 0; text: qsTr("No applications found") }
    }
}
