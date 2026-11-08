import QtQuick

QtObject {
    id: shell
    required property var applications
    readonly property int barHeight: 44
    property TopBar topBar: TopBar {
        height: shell.barHeight
        onLauncherRequested: shell.toggleLauncher()
        onControlsRequested: shell.toggleControls()
    }
    property LauncherPanel launcher: LauncherPanel {
        applications: shell.applications
        barHeight: shell.barHeight
    }
    property ControlPanel controls: ControlPanel {
        barHeight: shell.barHeight
    }
    function toggleLauncher() {
        controls.hide()
        launcher.visible = !launcher.visible
    }
    function toggleControls() {
        launcher.hide()
        controls.visible = !controls.visible
    }
}
