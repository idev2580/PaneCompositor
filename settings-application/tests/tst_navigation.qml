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
        property bool xwaylandScaleApps: false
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
        function setXwaylandScaleApps(enabled) {
            xwaylandScaleApps = enabled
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

    // Fake shortcut client. Mirrors the C++ ShortcutSettingsClient API.
    QtObject {
        id: fakeShortcutClient

        property bool available: true
        property bool capturing: false
        property var shortcuts: [
            { "id": "launcher.toggle", "label": "Open or close the launcher",
              "default_keys": ["Super"], "keys": ["Super"] },
            { "id": "window.focus_next", "label": "Focus the next window",
              "default_keys": ["Alt+F1"], "keys": ["Alt+F1"] },
            { "id": "session.quit", "label": "Quit the compositor",
              "default_keys": ["Alt+Escape"], "keys": ["Alt+Escape"] }
        ]

        signal captured(string key)

        function refresh() {
        }
        function setShortcuts(changes) {
            const next = shortcuts.map(function (action) {
                const copy = Object.assign({}, action)
                if (changes[action.id] !== undefined)
                    copy.keys = changes[action.id]
                return copy
            })
            shortcuts = next
            return true
        }
        // Like the compositor: a default key another action holds stays there.
        function resetShortcut(id) {
            const others = []
            shortcuts.forEach(function (action) {
                if (action.id !== id)
                    action.keys.forEach(function (key) { others.push(key) })
            })
            shortcuts = shortcuts.map(function (action) {
                const copy = Object.assign({}, action)
                if (action.id === id)
                    copy.keys = action.default_keys.filter(function (key) {
                        return others.indexOf(key) < 0
                    })
                return copy
            })
            return true
        }
        function restoreDefaults() {
            capturing = false
            shortcuts = shortcuts.map(function (action) {
                const copy = Object.assign({}, action)
                copy.keys = action.default_keys
                return copy
            })
        }
        function startCapture() {
            capturing = true
            return true
        }
        function cancelCapture() {
            capturing = false
            captured("")
        }
        // Test helper: the compositor reported a key.
        function press(key) {
            capturing = false
            captured(key)
        }
    }

    Main {
        id: appWin

        displayClient: fakeClient
        inputClient: fakeInputClient
        shellClient: fakeShellClient
        shortcutClient: fakeShortcutClient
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
        fakeShortcutClient.restoreDefaults()
        appWin.width = 960
        appWin.height = 640
        fakeClient.available = true
        fakeClient.touchDevices = []
        fakeClient.xwaylandScaleApps = false
        fakeClient.refreshCount = 0
        fakeInputClient.tapToClick = true
        fakeInputClient.available = true
        fakeShellClient.barPosition = "top"
        fakeShellClient.barMonitors = "primary"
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

    function test_xwaylandScaleDefaultsToNotEnlarged() {
        clickRow("display")
        let combo = null
        tryVerify(function () {
            combo = findChild(detailPage(), "xwaylandScaleCombo")
            return combo !== null
        })
        compare(combo.count, 2)
        compare(combo.currentIndex, 0)
        fakeClient.xwaylandScaleApps = true
        compare(combo.currentIndex, 1)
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
        shoot("wide-shell.png")
    }

    function shortcutKeys(id) {
        for (const action of fakeShortcutClient.shortcuts) {
            if (action.id === id)
                return action.keys
        }
        return null
    }

    function shortcutButton(name) {
        let button = null
        tryVerify(function () {
            button = findChild(detailPage(), name)
            return button !== null && button.visible
        })
        return button
    }

    function test_shortcutsWide() {
        fakeShortcutClient.restoreDefaults()
        clickRow("shortcuts")
        let add = shortcutButton("addKey-session.quit")
        verify(add.icon.name !== "", "Add button has an icon")
        shoot("wide-shortcuts.png")

        // Add a free key.
        mouseClick(add, add.width / 2, add.height / 2)
        verify(fakeShortcutClient.capturing)
        const cancel = shortcutButton("cancelCapture-session.quit")
        compare(cancel.icon.name, "dialog-cancel")
        shoot("wide-shortcuts-capturing.png")
        fakeShortcutClient.press("Alt+F4")
        tryVerify(function () {
            return shortcutKeys("session.quit").indexOf("Alt+F4") >= 0
        })
        compare(shortcutKeys("session.quit").length, 2)

        // Reserved keys are refused with a message.
        add = shortcutButton("addKey-session.quit")
        mouseClick(add, add.width / 2, add.height / 2)
        fakeShortcutClient.press("Ctrl+Alt+F2")
        const message = findChild(detailPage(), "shortcutMessage")
        tryVerify(function () { return message.visible })
        compare(shortcutKeys("session.quit").length, 2)

        // A key owned by another action asks before moving.
        add = shortcutButton("addKey-session.quit")
        mouseClick(add, add.width / 2, add.height / 2)
        fakeShortcutClient.press("Alt+F1")
        const dialog = findChild(detailPage(), "confirmDialog")
        tryVerify(function () { return dialog.opened })
        dialog.customFooterActions[0].trigger()
        tryVerify(function () { return !dialog.visible })
        tryVerify(function () {
            return shortcutKeys("window.focus_next").length === 0
        })
        verify(shortcutKeys("session.quit").indexOf("Alt+F1") >= 0)
        shoot("wide-shortcuts-moved.png")

        // Resetting focus_next asks to take Alt+F1 back from quit.
        const resetNext = shortcutButton("resetKeys-window.focus_next")
        verify(resetNext.enabled)
        mouseClick(resetNext, resetNext.width / 2, resetNext.height / 2)
        tryVerify(function () { return dialog.opened })
        dialog.customFooterActions[0].trigger()
        tryVerify(function () { return !dialog.visible })
        tryVerify(function () {
            return shortcutKeys("window.focus_next").indexOf("Alt+F1") >= 0
        })
        verify(shortcutKeys("session.quit").indexOf("Alt+F1") < 0)

        // Reset brings quit's default back.
        const reset = shortcutButton("resetKeys-session.quit")
        verify(reset.enabled)
        mouseClick(reset, reset.width / 2, reset.height / 2)
        tryVerify(function () {
            return shortcutKeys("session.quit").length === 1
        })
        compare(shortcutKeys("session.quit")[0], "Alt+Escape")
        shoot("wide-shortcuts-after.png")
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
