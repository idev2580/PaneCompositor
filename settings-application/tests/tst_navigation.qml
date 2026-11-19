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

    Main {
        id: appWin

        displayClient: fakeClient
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
