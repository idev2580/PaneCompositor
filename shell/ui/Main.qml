pragma ComponentBehavior: Bound
import QtQuick

QtObject {
    id: shell
    required property var applications
    required property var windows
    required property var session
    required property var shellSettings
    required property var barScreens
    readonly property int barHeight: 44
    readonly property bool barOnTop: shellSettings.barPosition !== "bottom"
    onBarOnTopChanged: {
        for (let i = 0; i < bars.count; ++i) barScreens.repositionBar(bars.objectAt(i))
        shell.closeIconMenu()
    }
    // Orientation, monitor-mode and screen changes rebuild the bars and
    // dismiss every floating panel.
    property Connections targetWatcher: Connections {
        target: shell.barScreens
        function onTargetsChanged() { shell.tasks.hide(); shell.closeIconMenu() }
    }
    // One bar per target screen; kept for tests and single-bar callers.
    property var topBar: bars.count > 0 ? bars.objectAt(0) : null
    property Instantiator bars: Instantiator {
        model: shell.barScreens.targets
        delegate: TopBar {
            required property var modelData
            height: shell.barHeight
            applications: shell.applications
            windows: shell.windows
            portrait: modelData.portrait
            positionTop: shell.barOnTop
            targetWidth: modelData.width
            onLauncherRequested: shell.toggleLauncher()
            onControlsRequested: shell.toggleControls()
            onWindowsRequested: function(appId) { shell.requestTasks(appId) }
            onMenuRequested: function(appId, clickX, barWidth) { shell.openIconMenu(appId, clickX, barWidth) }
        }
        onObjectAdded: function(index, object) { shell.barScreens.configureBar(object, model[index].screen) }
    }
    property WindowList tasks: WindowList {
        applications: shell.applications
        windows: shell.windows
        barHeight: shell.barHeight
    }
    // The icon menu is a separate layer-shell panel created fresh on every
    // open, so its position is always configured before first show.
    // Resolved against this file so it works from sources and from the
    // compiled module alike.
    property var iconMenu: null
    property var iconMenuComponent: null
    Component.onCompleted: iconMenuComponent = Qt.createComponent(Qt.resolvedUrl("IconMenuPanel.qml"))
    property LauncherPanel launcher: LauncherPanel {
        applications: shell.applications
        windows: shell.windows
        session: shell.session
    }
    property ControlPanel controls: ControlPanel { barHeight: shell.barHeight }
    function toggleLauncher() {
        controls.hide()
        tasks.hide()
        closeIconMenu()
        launcher.toggle()
    }
    function toggleControls() {
        launcher.dismiss()
        tasks.hide()
        closeIconMenu()
        controls.visible = !controls.visible
    }
    function requestTasks(appId) {
        launcher.dismiss()
        controls.hide()
        closeIconMenu()
        tasks.appId = appId
        tasks.visible = !tasks.visible || tasks.previousAppId !== appId
        tasks.previousAppId = appId
    }
    function closeIconMenu() {
        if (iconMenu !== null) {
            iconMenu.visible = false
            iconMenu.destroy()
            iconMenu = null
        }
    }
    function openIconMenu(appId, clickX, barWidth) {
        launcher.dismiss()
        controls.hide()
        tasks.hide()
        closeIconMenu()
        const fresh = iconMenuComponent.createObject(shell, {
            "applications": shell.applications,
            "windows": shell.windows,
            "barHeight": shell.barHeight,
            "appId": appId,
            "selectedWindow": null
        })
        if (fresh === null) return
        iconMenu = fresh
        const menuWidth = iconMenu.width
        const anchorX = isFinite(clickX) ? clickX : barWidth / 2
        const x = Math.max(0, Math.min(anchorX - 8, barWidth - menuWidth))
        barScreens.configureMenu(iconMenu, x, shell.barHeight)
    }
}
