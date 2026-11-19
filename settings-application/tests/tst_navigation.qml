import QtQuick
import QtTest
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

        function refresh() {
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
        let target = null
        const kids = appWin.contentItem.children
        for (let i = 0; i < kids.length; i++) {
            if (kids[i].visible) {
                target = kids[i]
                break
            }
        }
        verify(target !== null, "visible shoot target")
        console.log("SHOOT", name, "win", appWin.width + "x" + appWin.height,
                    "visible", appWin.visible, "visibility", appWin.visibility,
                    "target", target.objectName, target.width + "x" + target.height)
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

    function cleanup() {
        appWin.width = 960
        appWin.height = 640
        appWin.currentCategory = ""
        appWin.detailOpen = false
        fakeClient.available = true
        fakeClient.touchDevices = []
        fakeInputClient.tapToClick = true
        fakeInputClient.available = true
        fakeShellClient.barPosition = "top"
        fakeShellClient.barMonitors = "primary"
        fakeShellClient.available = true
        tryCompare(appWin, "width", 960)
    }

    function test_wideNothingSelected() {
        verify(!appWin.isNarrow)
        const wide = findChild(appWin, "wideRow")
        verify(wide.visible)
        verify(findChild(wide, "detailPlaceholder").visible)
        shoot("wide-none.png")
    }

    function test_selectDisplayWide() {
        const wide = findChild(appWin, "wideRow")
        const row = findChild(wide, "categoryRow-display")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "display")
        tryVerify(function () {
            return findChild(wide, "monitorCanvas") !== null
        })
        verify(findChild(wide, "monitorForm") !== null)
        tryVerify(function () {
            return findChild(wide, "detailPlaceholder") === null
        })
        shoot("wide-display.png")
    }

    function test_duplicateTouchNamesStayDistinct() {
        fakeClient.touchDevices = [
            { "name": "ELAN Touchscreen", "id": "touch:ELAN|04f3:AAAA|s1|p1" },
            { "name": "ELAN Touchscreen", "id": "touch:ELAN|04f3:BBBB|s2|p2" }
        ]
        const wide = findChild(appWin, "wideRow")
        const row = findChild(wide, "categoryRow-display")
        mouseClick(row, row.width / 2, row.height / 2)
        let combo = null
        tryVerify(function () {
            combo = findChild(wide, "touchCombo")
            return combo !== null
        })
        compare(combo.count, 3)
        verify(combo.textAt(1) !== combo.textAt(2))
        verify(combo.textAt(1).indexOf("ELAN Touchscreen") === 0)
    }

    function test_selectInputsWide() {
        const wide = findChild(appWin, "wideRow")
        const row = findChild(wide, "categoryRow-inputs")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "inputs")
        let toggle = null
        tryVerify(function () {
            toggle = findChild(wide, "tapToClickSwitch")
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
    }

    function test_selectShellWide() {
        const wide = findChild(appWin, "wideRow")
        const row = findChild(wide, "categoryRow-shell")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "shell")
        let position = null
        let monitors = null
        tryVerify(function () {
            position = findChild(wide, "barPositionCombo")
            monitors = findChild(wide, "barMonitorsCombo")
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
    }

    function test_narrowShellDetail() {
        appWin.width = 640
        appWin.height = 480
        tryCompare(appWin, "isNarrow", true)
        const list = findChild(appWin, "narrowList")
        tryVerify(function () {
            return list.visible
        })
        const row = findChild(list, "categoryRow-shell")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "shell")
        verify(appWin.detailOpen)
        const detail = findChild(appWin, "narrowDetail")
        tryVerify(function () {
            const combo = findChild(detail, "barPositionCombo")
            return detail.visible && combo !== null && combo.visible
        })
        verify(findChild(detail, "barMonitorsCombo") !== null)
        const back = findChild(detail, "backButton")
        mouseClick(back, back.width / 2, back.height / 2)
        tryVerify(function () {
            return !appWin.detailOpen && list.visible
        })
    }

    function test_narrowInputsDetail() {
        appWin.width = 640
        appWin.height = 480
        tryCompare(appWin, "isNarrow", true)
        const list = findChild(appWin, "narrowList")
        tryVerify(function () {
            return list.visible
        })
        const row = findChild(list, "categoryRow-inputs")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "inputs")
        verify(appWin.detailOpen)
        const detail = findChild(appWin, "narrowDetail")
        tryVerify(function () {
            const toggle = findChild(detail, "tapToClickSwitch")
            return detail.visible && toggle !== null && toggle.visible
        })
        const back = findChild(detail, "backButton")
        mouseClick(back, back.width / 2, back.height / 2)
        tryVerify(function () {
            return !appWin.detailOpen && list.visible
        })
    }

    function test_narrowListAndDetail() {
        appWin.width = 640
        appWin.height = 480
        tryCompare(appWin, "isNarrow", true)
        const list = findChild(appWin, "narrowList")
        tryVerify(function () {
            return list.visible
        })
        shoot("narrow-none.png")
        const row = findChild(list, "categoryRow-display")
        verify(row !== null)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(appWin.currentCategory, "display")
        verify(appWin.detailOpen)
        const detail = findChild(appWin, "narrowDetail")
        tryVerify(function () {
            return detail.visible && findChild(detail, "monitorCanvas") !== null
        })
        const back = findChild(detail, "backButton")
        verify(back.visible)
        shoot("narrow-display.png")
        mouseClick(back, back.width / 2, back.height / 2)
        tryVerify(function () {
            return !appWin.detailOpen && list.visible
        })
    }

    function test_wideningShowsDetailAgain() {
        appWin.width = 640
        appWin.height = 480
        const list = findChild(appWin, "narrowList")
        tryVerify(function () {
            return list.visible
        })
        const row = findChild(list, "categoryRow-display")
        mouseClick(row, row.width / 2, row.height / 2)
        verify(appWin.detailOpen)
        appWin.width = 960
        appWin.height = 640
        tryCompare(appWin, "isNarrow", false)
        const wide = findChild(appWin, "wideRow")
        tryVerify(function () {
            return wide.visible && findChild(wide, "monitorCanvas") !== null
        })
        compare(appWin.currentCategory, "display")
    }

    function test_unavailableCoversEverything() {
        fakeClient.available = false
        tryVerify(function () {
            return !findChild(appWin, "overviewPage").visible
        })
        verify(findChild(appWin, "noDaemonPage").visible)
        const retry = findChild(appWin, "retryButton")
        verify(retry.visible)
        retry.clicked()
    }
}
