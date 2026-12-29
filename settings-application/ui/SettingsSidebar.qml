// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

// Category list (column 0 of the page row). Entries are grouped visually
// under text section headers (Input & Output, Network, Shell Behavior,
// Power) without nested navigation; clicking any entry opens its page in
// column 1.
Kirigami.ScrollablePage {
    id: root

    property string currentCategory: ""

    signal selected(string id)

    title: qsTr("Settings")

    // Wide mode: the list column is resizable by dragging its separator.
    Kirigami.ColumnView.interactiveResizeEnabled: true
    Kirigami.ColumnView.preferredWidth: 220
    Kirigami.ColumnView.minimumWidth: 160
    Kirigami.ColumnView.maximumWidth: 320
    Kirigami.ColumnView.fillWidth: false

    ListModel {
        id: sectionModel

        ListElement { categoryId: "display"; title: QT_TR_NOOP("Display Settings"); group: QT_TR_NOOP("Input & Output") }
        ListElement { categoryId: "inputs"; title: QT_TR_NOOP("Inputs"); group: QT_TR_NOOP("Input & Output") }
        ListElement { categoryId: "sound"; title: QT_TR_NOOP("Sound"); group: QT_TR_NOOP("Input & Output") }
        ListElement { categoryId: "brightness"; title: QT_TR_NOOP("Brightness"); group: QT_TR_NOOP("Input & Output") }
        ListElement { categoryId: "network"; title: QT_TR_NOOP("Network"); group: QT_TR_NOOP("Network") }
        ListElement { categoryId: "bluetooth"; title: QT_TR_NOOP("Bluetooth"); group: QT_TR_NOOP("Network") }
        ListElement { categoryId: "shell"; title: QT_TR_NOOP("Shell"); group: QT_TR_NOOP("Shell Behavior") }
        ListElement { categoryId: "shortcuts"; title: QT_TR_NOOP("Shortcuts"); group: QT_TR_NOOP("Shell Behavior") }
        ListElement { categoryId: "default-apps"; title: QT_TR_NOOP("Default Applications"); group: QT_TR_NOOP("Shell Behavior") }
        ListElement { categoryId: "lock"; title: QT_TR_NOOP("Lock Screen"); group: QT_TR_NOOP("Shell Behavior") }
        ListElement { categoryId: "power"; title: QT_TR_NOOP("Power"); group: QT_TR_NOOP("Power") }
    }

    ListView {
        id: sidebarList
        model: sectionModel

        section.property: "group"
        section.delegate: Kirigami.ListSectionHeader {
            // Keep the full last row visible at the 480 px minimum height.
            topPadding: 4
            bottomPadding: 2
            required property string section

            objectName: "sectionHeader-" + section
            width: sidebarList.width
            text: qsTr(section)
        }

        delegate: ShellItemDelegate {
            id: row
            topPadding: 3
            bottomPadding: 3
            palette.text: highlighted ? Theme.textOnAccent : Theme.text
            palette.highlightedText: Theme.textOnAccent
            background: ShellButtonBackground {
                control: row
                implicitHeight: 28
                selected: row.highlighted
            }
            required property string categoryId
            required property string title

            objectName: "categoryRow-" + categoryId
            // The scroll bar overlays the ListView even when inactive.
            width: sidebarList.width - Kirigami.Units.gridUnit
            text: qsTr(title)
            highlighted: root.currentCategory === categoryId
            onClicked: root.selected(categoryId)
        }
    }
}
