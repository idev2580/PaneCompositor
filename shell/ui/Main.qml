pragma ComponentBehavior: Bound
import QtQuick

QtObject {
    id: shell
    required property var applications
    required property var windows
    required property var session
    required property var shellSettings
    required property var barScreens
    required property var network
    required property var bluetooth
    required property var rotation
    required property var brightness
    required property var audio
    readonly property int barHeight: 44
    readonly property bool barOnTop: shellSettings.barPosition !== "bottom"
    onBarOnTopChanged: {
        for (let i = 0; i < bars.count; ++i) barScreens.repositionBar(bars.objectAt(i))
    }
    // Orientation, monitor-mode and screen changes rebuild the bars and
    // dismiss every floating panel.
    property Connections targetWatcher: Connections {
        target: shell.barScreens
        function onTargetsChanged() { shell.tasks.hide() }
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
            network: shell.network
            portrait: modelData.portrait
            positionTop: shell.barOnTop
            targetWidth: modelData.width
            onLauncherRequested: shell.toggleLauncher()
            onControlsRequested: shell.toggleControls()
            onWindowsRequested: function(appId) { shell.requestTasks(appId) }
        }
        onObjectAdded: function(index, object) { shell.barScreens.configureBar(object, model[index].screen) }
    }
    property WindowList tasks: WindowList {
        applications: shell.applications
        windows: shell.windows
        barHeight: shell.barHeight
    }
    property LauncherPanel launcher: LauncherPanel {
        barOnTop: shell.barOnTop
        applications: shell.applications
        windows: shell.windows
        session: shell.session
    }
    property ControlPanel controls: ControlPanel {
        barHeight: shell.barHeight
        network: shell.network
        bluetooth: shell.bluetooth
        rotation: shell.rotation
        brightness: shell.brightness
        audio: shell.audio
    }
    function toggleLauncher() {
        controls.hide()
        tasks.hide()
        launcher.toggle()
    }
    function toggleControls() {
        launcher.dismiss()
        tasks.hide()
        controls.visible = !controls.visible
    }
    function requestTasks(appId) {
        launcher.dismiss()
        controls.hide()
        tasks.appId = appId
        tasks.visible = !tasks.visible || tasks.previousAppId !== appId
        tasks.previousAppId = appId
    }
}
