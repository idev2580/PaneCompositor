// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import "../../shell/ui"

Window {
    id: bar
    width: 420
    height: 44
    visible: true
    flags: Qt.FramelessWindowHint
    property bool positionTop: true
    property var modelData: ({height: 900})
    property var barScreens: null
    readonly property BarHintWindow hintWindow: BarHintWindow { sourceBar: bar }
    property string description: ""
    property int appClicks: 0
    property int trayClicks: 0
    property int otherTrayCalls: 0
    property int menuLoads: 0
    property int menuActions: 0
    property QtObject apps: QtObject {
        property var pinnedIds: []
        function application(id) {
            return {appId: id, name: bar.description, iconName: "", iconSource: ""}
        }
    }
    property QtObject clients: QtObject {
        property bool available: true
        property var windows: [1, 2, 3, 4].map(id => ({
            id, appId: "other", title: "Window " + id, active: false,
            minimized: false, maximized: false, fullscreen: false
        }))
        property var groups: [{key: "app", appId: "app", active: false, windows: [{id: 7}]}]
        function activate(id) { bar.appClicks++ }
        function setMinimized(id, enabled) { bar.appClicks++ }
        function setMaximized(id, enabled) { bar.appClicks++ }
        function close(id) { bar.appClicks++ }
        function centerWindow(id) { bar.appClicks++ }
    }
    Taskbar {
        width: 200
        height: bar.height
        portrait: false
        applications: bar.apps
        windows: bar.clients
    }
    TrayStrip {
        x: 384
        width: 36
        height: 40
        limit: 36
        onMenuRequested: (item, center) => bar.popup.toggle(item, center)
        tray: QtObject {
            signal itemsChanged()
            signal removed()
            signal menuFailed()
            property string title: bar.description
            property string icon: ""
            property bool menuOnly: false
            property bool hasMenu: true
            property var entries: [{id: 1, label: "Menu action", enabled: true, separator: false}]
            function loadMenu(id) { bar.menuLoads++ }
            function closeMenu() {}
            function trigger(id) { bar.menuActions++ }
            function items() { return [this] }
            function invoke(method, x, y) {
                if (method === "Activate") bar.trayClicks++
                else bar.otherTrayCalls++
            }
        }
    }
    property WindowList tasks: WindowList {
        applications: bar.apps
        windows: bar.clients
        width: 420
        height: Math.min(480, bar.modelData.height - bar.height)
        flags: Qt.FramelessWindowHint
        x: 0
        y: bar.positionTop ? 44 : bar.modelData.height - bar.height - height
    }
    property BarPopup popup: BarPopup {
        top: bar.positionTop
        center: bar.width / 2
        width: bar.width
        height: bar.modelData.height - bar.height
        x: 0
        y: top ? bar.height : 0
    }
    property PortalStatusPanel sharing: PortalStatusPanel {
        portalStatus: null
        width: 420
        height: 360
        flags: Qt.FramelessWindowHint
        x: 0
        y: bar.positionTop ? 44 : 856 - height
    }
}
