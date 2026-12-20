import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import "../ui"

TestCase {
    id: testCase

    name: "SettingsNavigation"
    when: windowShown

    // Fake daemon client with two monitors. Mirrors the C++ client API.
    QtObject {
        id: fakeClient

        property var outputs: ["HDMI-A-1", "eDP-1"]
        property string selectedOutput: "HDMI-A-1"
        property var outputInfo: ({
                "name": "HDMI-A-1",
                "description": "Fake HDMI",
                "width": 2560,
                "height": 1440,
                "refresh": 60000,
                "scale": 1.0,
                "transform": 0,
                "x": 1920,
                "y": 0,
                "enabled": true,
                "primary": false,
                "auto_rotate": false
            })
        property var modes: [
            {
                "width": 2560,
                "height": 1440,
                "refresh": 60000,
                "preferred": true,
                "current": true
            },
            {
                "width": 1920,
                "height": 1080,
                "refresh": 60000,
                "preferred": false,
                "current": false
            },
            {
                "width": 1920,
                "height": 1080,
                "refresh": 30000,
                "preferred": false,
                "current": false
            }
        ]
        property string primary: "eDP-1"
        property var allInfos: [
            {
                "name": "HDMI-A-1",
                "description": "Fake HDMI",
                "width": 2560,
                "height": 1440,
                "refresh": 60000,
                "scale": 1.0,
                "transform": 0,
                "x": 1920,
                "y": 0,
                "enabled": true,
                "primary": false,
                "auto_rotate": false
            },
            {
                "name": "eDP-1",
                "description": "Fake panel",
                "width": 1920,
                "height": 1080,
                "refresh": 60000,
                "scale": 1.0,
                "transform": 0,
                "x": 0,
                "y": 0,
                "enabled": true,
                "primary": true,
                "auto_rotate": false
            }
        ]
        property bool available: true
        property var touchDevices: []
        property var lastConfig: ({})
        property string lastPrimary: ""
        property int refreshCount: 0

        function refresh() {
            refreshCount += 1
        }
        function selectOutput(name) {
            selectedOutput = name
            for (let i = 0; i < allInfos.length; i++) {
                if (allInfos[i].name === name)
                    outputInfo = allInfos[i]
            }
        }
        function applyConfig(config) {
            return applyOutput(selectedOutput, config)
        }
        function applyOutput(name, config) {
            lastConfig = config
            let merged = Object.assign({}, outputInfo, config)
            outputInfo = merged
            return true
        }
        function setPrimary(name) {
            lastPrimary = name
            primary = name
            return true
        }
        function setOutputTouch(name, ids) {
            return true
        }
    }

    // Fake inputs client. Mirrors the C++ InputSettingsClient API.
    QtObject {
        id: fakeInputClient

        property bool tapToClick: true
        property bool available: true

        function refresh() {
        }
        function setTapToClick(enabled) {
            tapToClick = enabled
            return true
        }
    }

    // Fake shell client. Mirrors the C++ ShellSettingsClient API.
    QtObject {
        id: fakeShellClient

        property string barPosition: "top"
        property string barMonitors: "primary"
        property string colorScheme: "dark"
        property string mainColor: "purple"
        property bool available: true

        function refresh() {
        }
        function setBarPosition(position) {
            barPosition = position
            return true
        }
        function setBarMonitors(monitors) {
            barMonitors = monitors
            return true
        }
        function setColorScheme(scheme) {
            colorScheme = scheme
            return true
        }
        function setMainColor(color) {
            mainColor = color
            return true
        }
    }

    Main {
        id: appWin

        displayClient: fakeClient
        inputClient: fakeInputClient
        shellClient: fakeShellClient
        width: 960
        height: 640
        visible: true
    }

    function shoot(name) {
        const target = appWin.pageStack
        console.log("SHOOT", name, "win", appWin.width + "x" + appWin.height,
                    "visible", appWin.visible, "visibility", appWin.visibility)
        waitForRendering(target)
        let done = false
        let saved = false
        target.grabToImage(function (result) {
            saved = result.saveToFile("shots-" + name)
            done = true
        })
        tryVerify(function () {
            return done
        }, 10000)
        verify(saved, "screenshot saved: shots-" + name)
    }

    // Depth-first search of visual children for a visible item whose
    // `text` matches. Used for the button Kirigami.PlaceholderMessage
    // creates for its helpfulAction (it has no objectName).
    function findVisibleByText(item, text) {
        if (!item)
            return null
        if (item.visible && item.text === text)
            return item
        const kids = item.children
        for (let i = 0; i < kids.length; i++) {
            const found = findVisibleByText(kids[i], text)
            if (found)
                return found
        }
        return null
    }

    function sidebar() {
        return appWin.pageStack.get(0)
    }

    function detailPage() {
        return appWin.pageStack.get(1)
    }

    function clickRow(id) {
        const row = findChild(sidebar(), "categoryRow-" + id)
        verify(row !== null, "category row " + id)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, id)
    }

    // Narrow mode: the list column is the one shown.
    function listShown() {
        return !appWin.detailOpen && appWin.pageStack.currentIndex === 0
    }

    function goNarrow() {
        appWin.width = 640
        appWin.height = 480
        tryCompare(appWin, "isNarrow", true)
        tryVerify(listShown)
    }

    function findBack() {
        let back = null
        tryVerify(function () {
            back = findChild(detailPage(), "backButton")
            return back !== null && back.visible
        })
        // Let the page slide-in animation finish; ColumnView handles
        // presses itself while it is moving.
        tryVerify(function () {
            return !appWin.pageStack.columnView.moving
        })
        return back
    }

    function pressBack() {
        const back = findBack()
        mouseClick(back, back.width / 2, back.height / 2)
        tryVerify(listShown)
    }

    function cleanup() {
        appWin.width = 960
        appWin.height = 640
        fakeClient.available = true
        fakeClient.touchDevices = []
        fakeClient.refreshCount = 0
        fakeInputClient.tapToClick = true
        fakeInputClient.available = true
        fakeShellClient.barPosition = "top"
        fakeShellClient.barMonitors = "primary"
        fakeShellClient.colorScheme = "dark"
        fakeShellClient.mainColor = "purple"
        fakeShellClient.available = true
        appWin.currentCategory = ""
        appWin.rebuildPages()
        tryCompare(appWin, "width", 960)
        tryCompare(appWin, "isNarrow", false)
    }

    function test_wideNothingSelected() {
        verify(!appWin.isNarrow)
        compare(appWin.pageStack.depth, 2)
        compare(detailPage().objectName, "placeholderPage")
        tryCompare(appWin.pageStack.visibleItems, "length", 2)
        verify(findChild(detailPage(), "detailPlaceholder").visible)
        shoot("wide-none.png")
    }

    function test_wideSidebarWidth() {
        // Resizable list column: starts at its preferred width.
        compare(appWin.pageStack.columnView.columnResizeMode, Kirigami.ColumnView.DynamicColumns)
        tryCompare(sidebar(), "width", 220)
        verify(sidebar().Kirigami.ColumnView.interactiveResizeEnabled)
    }

    function test_selectDisplayWide() {
        clickRow("display")
        tryVerify(function () {
            return findChild(detailPage(), "monitorCanvas") !== null
        })
        verify(findChild(detailPage(), "monitorForm") !== null)
        compare(detailPage().objectName, "displayPage")
        compare(appWin.pageStack.depth, 2)
        verify(!findChild(detailPage(), "backButton").visible)
        tryCompare(appWin.pageStack.visibleItems, "length", 2)
        shoot("wide-display.png")
    }

    function test_duplicateTouchNamesStayDistinct() {
        fakeClient.touchDevices = [
            { "name": "ELAN Touchscreen", "id": "touch:ELAN|04f3:AAAA|s1|p1" },
            { "name": "ELAN Touchscreen", "id": "touch:ELAN|04f3:BBBB|s2|p2" }
        ]
        clickRow("display")
        let combo = null
        tryVerify(function () {
            combo = findChild(detailPage(), "touchCombo")
            return combo !== null
        })
        compare(combo.count, 3)
        verify(combo.textAt(1) !== combo.textAt(2))
        verify(combo.textAt(1).indexOf("ELAN Touchscreen") === 0)
    }

    function test_selectInputsWide() {
        clickRow("inputs")
        let toggle = null
        tryVerify(function () {
            toggle = findChild(detailPage(), "tapToClickSwitch")
            return toggle !== null
        })
        verify(toggle.visible)
        verify(toggle.checked)
        mouseClick(toggle, toggle.width / 2, toggle.height / 2)
        tryCompare(fakeInputClient, "tapToClick", false)
        tryVerify(function () {
            return !toggle.checked
        })
        mouseClick(toggle, toggle.width / 2, toggle.height / 2)
        tryCompare(fakeInputClient, "tapToClick", true)
        shoot("wide-inputs.png")
    }

    // Requirement 23: the settings app uses the shell's colour scheme.
    function test_colorSchemeColorsPages() {
        clickRow("shell")
        tryVerify(function () { return findChild(detailPage(), "colorSchemeCombo") !== null })
        const darkBackground = Theme.background.toString()
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, darkBackground))
        verify(Qt.colorEqual(appWin.palette.window, darkBackground))
        fakeShellClient.colorScheme = "light"
        verify(!Theme.dark)
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, Theme.background))
        verify(!Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, darkBackground))
        verify(Qt.colorEqual(appWin.palette.window, Theme.background))
        const purple = Theme.accent.toString()
        fakeShellClient.mainColor = "blue"
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.highlightColor, Theme.accent))
        verify(!Qt.colorEqual(Theme.accent, purple))
        fakeShellClient.colorScheme = "dark"
        fakeShellClient.mainColor = "purple"
    }

    function test_selectShellWide() {
        clickRow("shell")
        let position = null
        let monitors = null
        tryVerify(function () {
            position = findChild(detailPage(), "barPositionCombo")
            monitors = findChild(detailPage(), "barMonitorsCombo")
            return position !== null && monitors !== null
        })
        verify(position.visible)
        compare(position.currentValue, "top")
        compare(monitors.currentValue, "primary")
        position.currentIndex = 1
        position.activated(position.currentIndex)
        tryCompare(fakeShellClient, "barPosition", "bottom")
        monitors.currentIndex = 1
        monitors.activated(monitors.currentIndex)
        tryCompare(fakeShellClient, "barMonitors", "all")
        // Screenshot in the default scheme, before the colour combos change it.
        shoot("wide-shell.png")
        const scheme = findChild(detailPage(), "colorSchemeCombo")
        verify(scheme !== null)
        compare(scheme.currentValue, "dark")
        scheme.currentIndex = 1
        scheme.activated(scheme.currentIndex)
        tryCompare(fakeShellClient, "colorScheme", "light")
        const mainColor = findChild(detailPage(), "mainColorCombo")
        verify(mainColor !== null)
        compare(mainColor.currentValue, "purple")
        mainColor.currentIndex = 1
        mainColor.activated(mainColor.currentIndex)
        tryCompare(fakeShellClient, "mainColor", "blue")
    }

    function test_narrowShellDetail() {
        goNarrow()
        clickRow("shell")
        tryVerify(function () {
            return appWin.detailOpen
        })
        tryVerify(function () {
            const combo = findChild(detailPage(), "barPositionCombo")
            return combo !== null && combo.visible
        })
        verify(findChild(detailPage(), "barMonitorsCombo") !== null)
        pressBack()
    }

    function test_narrowInputsDetail() {
        goNarrow()
        clickRow("inputs")
        tryVerify(function () {
            return appWin.detailOpen
        })
        tryVerify(function () {
            const toggle = findChild(detailPage(), "tapToClickSwitch")
            return toggle !== null && toggle.visible
        })
        pressBack()
    }

    function test_narrowListAndDetail() {
        goNarrow()
        shoot("narrow-none.png")
        clickRow("display")
        tryVerify(function () {
            return appWin.detailOpen && findChild(detailPage(), "monitorCanvas") !== null
        })
        findBack()
        shoot("narrow-display.png")
        pressBack()
    }

    function test_narrowingShowsList() {
        clickRow("display")
        appWin.width = 640
        appWin.height = 480
        tryCompare(appWin, "isNarrow", true)
        tryVerify(listShown)
    }

    function test_wideningShowsDetailAgain() {
        goNarrow()
        clickRow("display")
        tryVerify(function () {
            return appWin.detailOpen
        })
        appWin.width = 960
        appWin.height = 640
        tryCompare(appWin, "isNarrow", false)
        tryCompare(appWin.pageStack.visibleItems, "length", 2)
        verify(findChild(detailPage(), "monitorCanvas") !== null)
        compare(appWin.currentCategory, "display")
    }

    function test_unavailableCoversEverything() {
        fakeClient.available = false
        tryCompare(appWin.pageStack, "depth", 1)
        compare(appWin.pageStack.get(0).objectName, "noDaemonPage")
        let retry = null
        tryVerify(function () {
            retry = findVisibleByText(appWin.pageStack.get(0), "Retry")
            return retry !== null
        })
        mouseClick(retry, retry.width / 2, retry.height / 2)
        tryCompare(fakeClient, "refreshCount", 1)
        shoot("no-daemon.png")
        fakeClient.available = true
        tryCompare(appWin.pageStack, "depth", 2)
        compare(sidebar().objectName, "sidebarPage")
    }
}
