// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

ListView {
    id: menu
    objectName: "trayMenu"
    required property var item
    property var parents: []
    signal dismissed()
    function openRoot() {
        parents = []
        item.loadMenu(0)
    }
    clip: true
    model: item ? item.entries : []
    ScrollBar.vertical: ScrollBar { id: scroll; visible: size < 1 }
    header: ShellToolButton {
        objectName: "trayBack"
        visible: menu.parents.length > 0
        height: visible ? 36 : 0
        text: qsTr("‹ Back")
        onClicked: {
            menu.item.loadMenu(menu.parents[menu.parents.length - 1])
            menu.parents = menu.parents.slice(0, -1)
        }
    }
    delegate: Item {
        required property var modelData
        width: Math.max(0, menu.width - (scroll.visible ? scroll.width : 0))
        height: modelData.separator ? 9 : Theme.menuRowHeight
        Rectangle {
            visible: modelData.separator
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 1
            color: Theme.border
        }
        ShellToolButton {
            objectName: "trayAction" + modelData.id
            visible: !modelData.separator
            enabled: modelData.enabled
            anchors.fill: parent
            text: modelData.label
            contentItem: Label {
                text: (modelData.checked ? "✓  " : "") + modelData.label + (modelData.submenu ? "  ›" : "")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            onClicked: {
                if (modelData.submenu) {
                    menu.parents = menu.parents.concat([modelData.parentId])
                    menu.item.loadMenu(modelData.id)
                } else {
                    menu.item.trigger(modelData.id)
                    menu.dismissed()
                }
            }
        }
    }
}
