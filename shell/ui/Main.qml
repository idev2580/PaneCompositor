import QtQuick

QtObject {
    id: shell
    required property var applications
    required property var windows
    required property var session
    readonly property int barHeight: 44
    property TopBar topBar: TopBar {
        height: shell.barHeight
        applications: shell.applications
        windows: shell.windows
        onLauncherRequested: shell.toggleLauncher()
        onControlsRequested: shell.toggleControls()
        onWindowsRequested: function(appId) {
            shell.launcher.dismiss()
            shell.controls.hide()
            shell.tasks.appId = appId
            shell.tasks.visible = !shell.tasks.visible || shell.tasks.previousAppId !== appId
            shell.tasks.previousAppId = appId
        }
    }
    property WindowList tasks: WindowList {
        applications: shell.applications
        windows: shell.windows
        barHeight: shell.barHeight
    }
    property LauncherPanel launcher: LauncherPanel {
        applications: shell.applications
        windows: shell.windows
        session: shell.session
    }
    property ControlPanel controls: ControlPanel { barHeight: shell.barHeight }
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
}
