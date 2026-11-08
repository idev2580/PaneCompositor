import QtQuick
import QtTest
import "../ui"

TestCase {
    name: "ShellInteractions"
    ListModel {
        id: applications
        property string query: ""
        property string error: ""
        property bool launchResult: false
        property int lastLaunchedRow: -1
        function launch(row) {
            lastLaunchedRow = row
            return launchResult
        }
        ListElement { name: "Terminal"; iconName: "utilities-terminal"; iconSource: "" }
    }
    Main { id: shell; applications: applications }
    function cleanup() {
        shell.launcher.hide()
        shell.controls.hide()
        applications.launchResult = false
        applications.lastLaunchedRow = -1
    }
    function test_panelsAreMutuallyExclusive() {
        shell.toggleLauncher()
        verify(shell.launcher.visible)
        verify(!shell.controls.visible)
        shell.toggleControls()
        verify(!shell.launcher.visible)
        verify(shell.controls.visible)
        shell.toggleControls()
        verify(!shell.controls.visible)
    }
    function test_launchOnlyClosesOnSuccess() {
        shell.toggleLauncher()
        const list = findChild(shell.launcher, "applicationsList")
        compare(list.count, 1)
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        const button = list.itemAtIndex(0)
        button.clicked()
        compare(applications.lastLaunchedRow, 0)
        verify(shell.launcher.visible)
        applications.launchResult = true
        button.clicked()
        verify(!shell.launcher.visible)
    }
    function test_topBarButtons() {
        findChild(shell.topBar, "launcherButton").clicked()
        verify(shell.launcher.visible)
        findChild(shell.topBar, "controlsButton").clicked()
        verify(shell.controls.visible)
        verify(!shell.launcher.visible)
    }
    function test_searchForwardsQuery() {
        const search = findChild(shell.launcher, "launcherSearch")
        verify(search !== null)
        search.text = "Terminal"
        compare(applications.query, "Terminal")
        search.text = ""
    }
    function test_clockRefreshes() {
        const clock = findChild(shell.topBar, "clock")
        verify(clock !== null)
        clock.currentTime = new Date(2000, 0, 1, 0, 0)
        tryVerify(function() { return clock.currentTime.getFullYear() > 2000 }, 2000)
        verify(clock.text.length > 0)
    }
}
