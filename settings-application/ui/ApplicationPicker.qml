// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GridLayout {
    id: root

    required property string label
    required property var types
    required property var page
    property string description: ""
    property bool singleType: false
    readonly property var choices: page.apps.filter(app => types.every(type => app.types.includes(type)))
    readonly property string current: page.defaults[types[0]] || ""
    readonly property bool mixed: types.some(type => (page.defaults[type] || "") !== current)
    columns: width < 460 ? 1 : 2
    columnSpacing: Kirigami.Units.largeSpacing
    rowSpacing: Kirigami.Units.smallSpacing

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Label {
            Layout.fillWidth: true
            text: root.label
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: root.description
            color: Theme.textSecondary
            font: Kirigami.Theme.smallFont
            wrapMode: Text.Wrap
        }
    }
    ShellComboBox {
        id: picker
        objectName: (root.singleType ? "single-" : "app-") + root.types[0]
        Accessible.name: root.label
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: root.columns === 2 ? root.width * 0.5 : 200
        enabled: !root.page.busy && count > 0
        model: root.choices
        textRole: "name"
        // Reapply the effective selection after a rejected or partial update.
        currentIndex: root.page.busy || root.mixed ? -1
                      : root.choices.findIndex(app => app.id === root.current)
        displayText: root.mixed ? qsTr("Different apps")
                     : currentIndex >= 0 ? currentText
                     : root.page.busy ? qsTr("Loading…")
                     : root.current || (count ? qsTr("Not set") : qsTr("No compatible app"))
        onActivated: index => root.page.save(root.types, root.choices[index].id)
    }
}
