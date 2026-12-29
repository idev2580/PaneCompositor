// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0

PanelWindow {
    id: popup
    required property bool top
    property var item: null
    readonly property bool menuVisible: visible && !!item
    property real center
    width: Screen.width
    color: "transparent"

    function toggle(target, xCenter) {
        if (visible && target === item) {
            hide()
            return
        }
        if (item) item.closeMenu()
        item = target
        center = xCenter
        if (item) menu.openRoot()
        else clock.reset()
        show()
    }
    onVisibleChanged: if (!visible) {
        if (item) item.closeMenu()
        item = null
    }
    Connections {
        target: popup.item
        function onRemoved() { popup.hide() }
        function onMenuFailed() { popup.hide() }
    }
    DismissArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onDismissed: popup.hide()
    }
    ShellSurface {
        id: surface
        objectName: "barPopupContent"
        width: Math.min(parent.width, popup.item ? 300 : 560)
        height: Math.min(parent.height, popup.item ? menu.contentHeight + 2 * Theme.menuPadding : 320)
        x: Math.max(0, Math.min(parent.width - width, popup.center - width / 2))
        y: popup.top ? 0 : parent.height - height
        // Disabled rows and empty space are inside the menu, not outside it.
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
        HintSlot {
            id: slot
            objectName: "calendarHintSlot"
            panel: surface
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: Theme.panelPadding
            compact: true
            visible: !popup.item
            blocked: popup.menuVisible
        }
        ClockPanel {
            id: clock
            anchors.fill: parent
            anchors.margins: Theme.panelPadding
            anchors.bottomMargin: Theme.panelPadding + slot.height + 4
            visible: !popup.item
        }
        TrayMenu {
            id: menu
            anchors.fill: parent
            anchors.margins: Theme.menuPadding
            visible: popup.menuVisible
            item: popup.item
            onDismissed: popup.hide()
        }
    }
}
