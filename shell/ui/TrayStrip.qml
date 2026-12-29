// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

ListView {
    id: strip
    objectName: "trayStrip"
    required property var tray
    required property real limit
    signal menuRequested(var item, real center)
    orientation: ListView.Horizontal
    clip: true
    model: []
    onTrayChanged: model = tray ? tray.items() : []
    Connections {
        target: strip.tray
        function onItemsChanged() { strip.model = strip.tray.items() }
    }
    visible: count > 0 && limit > 0
    implicitWidth: Math.min(count * 36, limit)
    implicitHeight: 40
    boundsBehavior: Flickable.StopAtBounds
    delegate: ShellToolButton {
        id: button
        required property var modelData
        objectName: "trayButton"
        width: 36
        height: 40
        Accessible.name: modelData.title
        ShellToolTip { text: parent.modelData.title }
        contentItem: Image {
            source: button.modelData.icon
            fillMode: Image.PreserveAspectFit
            sourceSize: Qt.size(24, 24)
            Label {
                anchors.centerIn: parent
                visible: parent.status !== Image.Ready
                text: button.modelData.title.charAt(0)
            }
        }
        function invoke(which) {
            const pos = mapToGlobal(width / 2, height / 2)
            if (which === Qt.RightButton || (which === Qt.LeftButton && modelData.menuOnly)) {
                if (modelData.hasMenu)
                    strip.menuRequested(modelData, mapToItem(null, width / 2, 0).x)
                else modelData.invoke("ContextMenu", pos.x, pos.y)
            } else modelData.invoke(which === Qt.MiddleButton ? "SecondaryActivate" : "Activate", pos.x, pos.y)
        }
        onClicked: invoke(Qt.LeftButton)
        inputArea.middleEnabled: true
        inputArea.onContextRequested: button.invoke(Qt.RightButton)
        inputArea.onMiddleClicked: button.invoke(Qt.MiddleButton)
    }
}
