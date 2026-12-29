// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

Window {
    id: presenter
    objectName: "barHintWindow"
    // TopBar supplies these properties; standalone tests use the same contract.
    required property var sourceBar
    readonly property bool positionTop: sourceBar.positionTop
    readonly property var barScreens: sourceBar.barScreens
    property Item body: null
    property int outputHeight: sourceBar.modelData?.height ?? 700
    transientParent: null
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus

    // The calendar and tray menu share a window, not a hover policy.
    // Centred panels prefer external space before using their own slot.
    function panelRole(panel) {
        if (panel instanceof BarPopup) return panel.menuVisible ? "menu" : "reserved"
        if (panel instanceof WindowList || panel instanceof PortalStatusPanel) return "center"
        if (panel instanceof PanelWindow) return "reserved"
        return ""
    }

    function present(rect) {
        const bar = sourceBar
        const output = Qt.rect(0, 0, bar.width, outputHeight)
        const edge = positionTop ? "top" : "bottom"
        if (barScreens) {
            if (barScreens.configureHint(bar, presenter, output, rect, edge) === false)
                return false
        } else {
            // Standalone TopBar previews have no screen manager.
            if (Qt.platform.pluginName === "wayland") return false
            x = rect.x
            y = rect.y
            width = rect.width
            height = rect.height
        }
        show()
        return true
    }
}
