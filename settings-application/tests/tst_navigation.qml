// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtTest
import Pane.Input 1.0
import org.kde.kirigami as Kirigami
import "../ui"
import "ButtonChecks.js" as Buttons
import "ButtonEffects.js" as Effects

TestCase {
    id: testCase

    name: "SettingsNavigation"
    when: windowShown
    property var actions: []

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
        property bool autoHiDpi: true
        property var lastConfig: ({})
        property string lastPrimary: ""
        property int refreshCount: 0
        property int configCount: 0
        property int selectionCount: 0

        function refresh() {
            refreshCount += 1
        }
        function selectOutput(name) {
            actions.push(["select", name])
            ++selectionCount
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
            actions.push(["output", name, config])
            ++configCount
            lastConfig = config
            let merged = Object.assign({}, outputInfo, config)
            outputInfo = merged
            return true
        }
        function setPrimary(name) {
            actions.push(["primary", name])
            lastPrimary = name
            primary = name
            return true
        }
        function setOutputTouch(name, ids) {
            actions.push(["touch", name, ids])
            return true
        }
        function setXwaylandScaleApps(enabled) {
            actions.push(["xwayland", enabled])
            xwaylandScaleApps = enabled
            return true
        }
        function setAutoHiDpi(enabled) {
            actions.push(["autoHiDpi", enabled])
            autoHiDpi = enabled
            return true
        }
    }

    // Fake inputs client. Mirrors the C++ InputSettingsClient API.
    QtObject {
        id: fakeInputClient

        property bool tapToClick: true
        property bool touchpadNaturalScroll: false
        function setTouchpadNaturalScroll(enabled) {
            actions.push(["touchpadNaturalScroll", enabled])
            touchpadNaturalScroll = enabled
            return true
        }
        property bool mouseNaturalScroll: false
        function setMouseNaturalScroll(enabled) {
            actions.push(["mouseNaturalScroll", enabled])
            mouseNaturalScroll = enabled
            return true
        }
        property string virtualKeyboard: ""
        property var virtualKeyboards: [
            { "id": "/usr/share/applications/org.fcitx.Fcitx5.desktop", "name": "Fcitx 5" }
        ]
        property var keyRemaps: ({})
        property bool available: true

        function refresh() {
        }
        function setTapToClick(enabled) {
            actions.push(["tapToClick", enabled])
            tapToClick = enabled
            return true
        }
        function setVirtualKeyboard(path) {
            actions.push(["virtualKeyboard", path])
            virtualKeyboard = path
            return true
        }
        function setKeyRemaps(remaps) {
            keyRemaps = remaps
            return true
        }
        function addKeyRemap(fromKey, toKeysym) {
            actions.push(["addRemap", fromKey, toKeysym])
            const next = Object.assign({}, keyRemaps)
            next[fromKey] = toKeysym
            keyRemaps = next
            return true
        }
        function removeKeyRemap(fromKey) {
            actions.push(["removeRemap", fromKey])
            const next = Object.assign({}, keyRemaps)
            delete next[fromKey]
            keyRemaps = next
            return true
        }
    }

    // Fake shell client. Mirrors the C++ ShellSettingsClient API.
    QtObject {
        id: fakeShellClient
        property var transparency: ({ launcher: 12, controls: 12 })
        function setTransparency(panel, percent) {
            let copy = Object.assign({}, transparency)
            copy[panel] = percent
            transparency = copy
            return true
        }

        property string barPosition: "top"
        property string barMonitors: "primary"
        property string colorScheme: "dark"
        property string mainColor: "purple"
        property string wallpaperPath: ""
        property string wallpaperType: "color"
        property string wallpaperFit: "cover"
        function setWallpaperPath(path) { actions.push(["wallpaperPath", path]); wallpaperPath = path }
        function setWallpaperType(type) { actions.push(["wallpaperType", type]); wallpaperType = type }
        function setWallpaperFit(fit) { actions.push(["wallpaperFit", fit]); wallpaperFit = fit }
        property bool available: true

        function refresh() {
        }
        function setBarPosition(position) {
            actions.push(["barPosition", position])
            barPosition = position
            return true
        }
        function setBarMonitors(monitors) {
            actions.push(["barMonitors", monitors])
            barMonitors = monitors
            return true
        }
        function setColorScheme(scheme) {
            actions.push(["colorScheme", scheme])
            colorScheme = scheme
            return true
        }
        function setMainColor(color) {
            actions.push(["mainColor", color])
            mainColor = color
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
            actions.push(["shortcuts", changes])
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
            actions.push(["reset", id])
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
            actions.push(["capture"])
            capturing = true
            return true
        }
        function cancelCapture() {
            actions.push(["cancelCapture"])
            capturing = false
            captured("")
        }
        // Test helper: the compositor reported a key.
        function press(key) {
            capturing = false
            captured(key)
        }
    }

    FakeDaemon {
        id: fakeNetwork

        replies: ({
            GetWifiAvailable: true,
            GetWifiEnabled: true,
            GetScanning: false,
            GetConnections: [
                { uuid: "u-home", name: "Home", type: "wifi", ssid: "Home", state: "connected", autoconnect: true, priority: 0, allUsers: false },
                { uuid: "u-wired", name: "Wired connection 1", type: "ethernet", ssid: "", state: "", autoconnect: true, priority: 0, allUsers: true }
            ],
            GetNetworks: [
                { ssid: "Home", strength: 80, secured: true, needsPassword: true, passwordKind: "psk", enterprise: false, known: true, uuid: "u-home" },
                { ssid: "Corp", strength: 55, secured: true, needsPassword: false, passwordKind: "", enterprise: true, known: false, uuid: "" }
            ],
            GetConnectionSettings: {
                uuid: "u-home", name: "Home", type: "wifi", autoconnect: true, priority: 0, allUsers: false,
                metered: "default", ssid: "Home", hidden: false, macAddress: "default", security: "psk",
                passwordStorage: "user", ipv4Method: "auto", ipv4Addresses: [], ipv4Gateway: "", ipv4Dns: [],
                ipv4IgnoreAutoDns: false, ipv6Method: "auto", ipv6Addresses: [], ipv6Gateway: "", ipv6Dns: [],
                ipv6IgnoreAutoDns: false
            },
            GetConnectionDetails: { state: "connected", interface: "wlan0", ipv4Addresses: ["192.168.0.5/24"], ipv4Gateway: "192.168.0.1", ipv4Dns: ["192.168.0.1"], strength: 80, frequency: 5180, bitrate: 866000, security: "WPA2" },
            UpdateConnection: "",
            AddWifiConnection: { uuid: "u-new", error: "" },
            ForgetConnection: true,
            GetConnectionSecret: "hunter22",
            RequestScan: true
        })
    }
    FakeDaemon {
        id: fakeBluetooth

        replies: ({
            GetAvailable: true, GetPowered: true, GetDiscovering: true, GetDiscoverable: false,
            GetAdapterName: "pane-tablet",
            GetDevices: [
                { address: "AA", name: "Keyboard", paired: true, connected: true, trusted: true, blocked: false, type: "keyboard", battery: 70, state: "", error: "" },
                { address: "BB", name: "Speaker", paired: false, connected: false, trusted: false, blocked: false, type: "audio", battery: -1, state: "", error: "" }
            ]
        })
    }
    FakeDaemon {
        id: fakeAudio

        replies: ({
            GetAvailable: true,
            GetDevices: [{ device: "sink1", label: "Speakers", default: true }, { device: "sink2", label: "Headphones", default: false }],
            GetInputDevices: [{ device: "source1", label: "Microphone", default: true }],
            GetVolume: 0.5, GetMuted: false, GetInputVolume: 0.25, GetInputMuted: true
        })
    }
    FakeDaemon {
        id: fakeBrightness

        replies: ({
            GetDevices: [{ output: "eDP-1", label: "Panel (eDP-1)", kind: "backlight", internal: true }],
            GetBrightness: 0.4
        })
    }

    // Fake power client. Mirrors the C++ PowerSettingsClient API.
    QtObject {
        id: fakePowerClient

        property string powerButtonAction: "system"
        property string lidCloseAction: "system"
        property int screenOffTimeout: 0
        property int autoSuspendTimeout: 0
        property bool showBatteryPercentage: true
        property bool available: true

        function refresh() {
        }
        function setPowerButtonAction(action) {
            actions.push(["powerButton", action])
            powerButtonAction = action
            return true
        }
        function setLidCloseAction(action) {
            actions.push(["lidClose", action])
            lidCloseAction = action
            return true
        }
        function setScreenOffTimeout(seconds) {
            actions.push(["screenOffTimeout", seconds])
            screenOffTimeout = seconds
            return true
        }
        function setAutoSuspendTimeout(seconds) {
            actions.push(["autoSuspendTimeout", seconds])
            autoSuspendTimeout = seconds
            return true
        }
        function setShowBatteryPercentage(show) {
            actions.push(["battery", show])
            showBatteryPercentage = show
            return true
        }
    }

    // Fake org.pane.Settings.Lock client. Mirrors LockSettingsClient.
    QtObject {
        id: fakeLockClient

        signal pinChangeFinished(string error)
        property bool available: true
        property bool lockAfterScreenOff: true
        property int lockDelay: 0
        property bool pinSet: false
        property bool busy: false

        function refresh() {
        }
        function setLockAfterScreenOff(enabled) {
            actions.push(["lockAfter", enabled])
            lockAfterScreenOff = enabled
            return true
        }
        function setLockDelay(seconds) {
            actions.push(["delay", seconds])
            lockDelay = seconds
            return true
        }
        function setPin(password, pin) {
            actions.push(["setPin", password, pin])
            pinSet = true
            pinChangeFinished("")
        }
        function removePin(password) {
            actions.push(["removePin", password])
            pinSet = false
            pinChangeFinished("")
        }
    }

    FakeDaemon {
        id: fakeApps
        replies: ({
            GetApplications: {
                "first.desktop": { name: "First", types: ["text/plain"] },
                "second.desktop": { name: "Second", types: ["text/plain", "image/png"] }
            },
            GetDefaults: args => {
                const result = {}
                for (const type of args[0]) result[type] = "first.desktop"
                return result
            },
            SetDefault: args => ({ saved: args[1] === "second.desktop", defaults: { "text/plain": "second.desktop" } })
        })
    }

    Main {
        id: appWin

        displayClient: fakeClient
        inputClient: fakeInputClient
        shellClient: fakeShellClient
        shortcutClient: fakeShortcutClient
        applicationsObject: fakeApps
        networkObject: fakeNetwork
        bluetoothObject: fakeBluetooth
        audioObject: fakeAudio
        brightnessObject: fakeBrightness
        powerClient: fakePowerClient
        powerProfiles: QtObject {
            property var labels: ["Power Saver", "Balanced"]
            property bool busy: false
            property int current: 0
            function select(index) { actions.push(["profile", index]); current = index }
        }
        lockClient: fakeLockClient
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
    // `text` matches.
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
        Buttons.reveal(row)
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
        actions = []
        Buttons.closeDialogs()
        fakeShortcutClient.available = true
        fakeShortcutClient.restoreDefaults()
        appWin.width = 960
        appWin.height = 640
        fakeClient.available = true
        fakeClient.touchDevices = []
        fakeClient.xwaylandScaleApps = false
        fakeClient.autoHiDpi = true
        fakeClient.refreshCount = 0
        fakeClient.selectedOutput = "HDMI-A-1"
        fakeClient.outputInfo = fakeClient.allInfos[0]
        fakeClient.configCount = 0
        fakeClient.selectionCount = 0
        fakeLockClient.pinSet = false
        fakeLockClient.lockDelay = 0
        fakeLockClient.lockAfterScreenOff = true
        fakeInputClient.tapToClick = true
        fakeInputClient.touchpadNaturalScroll = false
        fakeInputClient.mouseNaturalScroll = false
        fakeInputClient.virtualKeyboard = ""
        fakeInputClient.keyRemaps = ({})
        fakeInputClient.available = true
        fakeShellClient.barPosition = "top"
        fakeShellClient.barMonitors = "primary"
        fakeShellClient.colorScheme = "dark"
        fakeShellClient.mainColor = "purple"
        fakeShellClient.available = true
        fakeShellClient.wallpaperType = "color"
        fakeShellClient.wallpaperPath = ""
        fakeNetwork.calls = []
        fakeBluetooth.calls = []
        fakeAudio.calls = []
        fakeBrightness.calls = []
        fakePowerClient.powerButtonAction = "system"
        fakePowerClient.lidCloseAction = "system"
        fakePowerClient.screenOffTimeout = 0
        fakePowerClient.autoSuspendTimeout = 0
        fakePowerClient.showBatteryPercentage = true
        fakePowerClient.available = true
        appWin.currentCategory = ""
        appWin.rebuildPages()
        tryCompare(appWin, "width", 960)
        tryCompare(appWin, "isNarrow", false)
    }

    function test_button_data() { return Buttons.rows() }
    function test_button(data) { Buttons.check(data) }
    function test_tap_data() { return Buttons.rows() }
    function test_tap(data) { Buttons.check(data, true) }
    function test_firstClick_data() { return Buttons.firstClickRows() }
    function test_firstClick(data) { Buttons.check(data, false) }
    function test_hideHint_data() { return Buttons.transitions() }
    function test_hideHint(data) { Buttons.hideHint(data) }
    function test_replaceHint_data() {
        return [{tag: "network.disconnect", next: "network.connect"},
                {tag: "device.pair", next: "device.connect"},
                {tag: "device.connect", next: "device.disconnect"},
                {tag: "connection.show", next: "connection.hide"},
                {tag: "connection.hide", next: "connection.show"}]
    }
    function test_replaceHint(data) { Buttons.replaceHint(data) }
    function test_adjacentButtons() { Buttons.adjacentButtons() }
    function test_denseSettings() { Buttons.denseSettings() }
    function test_monitorInput() { Buttons.monitorInput() }
    function test_positionTap_data() {
        return ["center", "left", "right", "top", "bottom"].map(edge => ({tag: edge}))
    }
    function test_positionTap(data) { Buttons.positionTap(data.tag) }
    function test_monitorScroll_data() {
        return ["wheel", "touch", "mouseBar", "touchBar"].map(tag => ({tag}))
    }
    function test_monitorScroll(data) {
        clickRow("display")
        const form = findChild(detailPage(), "monitorForm")
        Buttons.reveal(form)
        const view = form.contentItem
        const bar = form.ScrollBar.vertical
        verify(bar.visible && bar.interactive && bar.size < 1)
        const start = view.contentY
        const gutter = form.effectiveScrollBarWidth
        const x = Math.floor(bar.width / 2)
        const y = Math.floor(bar.height * bar.size / 2)
        if (data.tag === "wheel") {
            mouseWheel(view, 4, view.height / 2, 0, -120, Qt.NoButton)
        } else if (data.tag === "mouseBar") {
            mouseDrag(bar, x, y, 0, 60)
        } else {
            const onBar = data.tag === "touchBar"
            const target = onBar ? bar : view
            const px = onBar ? x : 4
            const py = onBar ? y : Math.floor(view.height / 2)
            const dy = onBar ? 12 : -12
            const sequence = touchEvent(target)
            sequence.press(0, target, px, py).commit()
            for (let i = 1; i <= 5; ++i) {
                sequence.move(0, target, px, py + dy * i).commit()
                wait(25)
            }
            const dragged = onBar ? bar.pressed : view.dragging
            sequence.release(0, target, px, py + dy * 5).commit()
            verify(dragged)
        }
        tryVerify(() => view.contentY > start)
        verify(bar.position > 0)
        compare(form.effectiveScrollBarWidth, gutter)
        compare(fakeClient.configCount, 0)
        compare(fakeClient.selectionCount, 0)
    }
    function test_comboChoices_data() { return Buttons.combos() }
    function test_comboChoices(data) { Buttons.comboChoices(data) }
    function test_comboEdges_data() { return Buttons.comboEdges() }
    function test_comboEdges(data) { Buttons.comboChoices(data) }
    function test_narrowDialog_data() { return Buttons.dialogs() }
    function test_narrowDialog(data) { Buttons.check(data, data.tap) }
    function test_monitorDrag_data() { return [{tag: "wide"}, {tag: "narrow"}] }
    function test_monitorDrag(data) { Buttons.monitorDrag(data.tag) }
    function test_bluetoothDrag() { Buttons.bluetoothDrag() }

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
        const autoHiDpi = findChild(detailPage(), "autoHiDpiSwitch")
        verify(autoHiDpi !== null)
        verify(autoHiDpi.checked)
        autoHiDpi.checked = false
        autoHiDpi.clicked()
        compare(fakeClient.autoHiDpi, false)
        const preset150 = findChild(detailPage(), "scalePreset-150")
        verify(preset150 !== null)
        preset150.clicked()
        compare(fakeClient.lastConfig.scale, 1.5)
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
        const pad = findChild(detailPage(), "touchpadNaturalScrollSwitch")
        const mouse = findChild(detailPage(), "mouseNaturalScrollSwitch")
        verify(!pad.checked && !mouse.checked)
        mouseClick(pad)
        tryCompare(fakeInputClient, "touchpadNaturalScroll", true)
        verify(!mouse.checked)
        mouseClick(mouse)
        tryCompare(fakeInputClient, "mouseNaturalScroll", true)
        mouseClick(pad)
        tryCompare(fakeInputClient, "touchpadNaturalScroll", false)
        verify(mouse.checked)
        const vkCombo = findChild(detailPage(), "virtualKeyboardCombo")
        verify(vkCombo !== null)
        compare(vkCombo.count, 2)
        compare(vkCombo.currentValue, "")
        vkCombo.currentIndex = 1
        vkCombo.activated(1)
        tryCompare(fakeInputClient, "virtualKeyboard", "/usr/share/applications/org.fcitx.Fcitx5.desktop")
        const fromCombo = findChild(detailPage(), "remapFromCombo")
        const toCombo = findChild(detailPage(), "remapToCombo")
        const addRemap = findChild(detailPage(), "addKeyRemapButton")
        verify(fromCombo !== null && toCombo !== null && addRemap !== null)
        compare(fromCombo.currentValue, "RALT")
        compare(toCombo.currentValue, "Hangul")
        addRemap.clicked()
        tryVerify(function () {
            return fakeInputClient.keyRemaps["RALT"] === "Hangul"
        })
        let removeBtn = null
        tryVerify(function () {
            removeBtn = findChild(detailPage(), "removeKeyRemap-RALT")
            return removeBtn !== null
        })
        removeBtn.clicked()
        tryVerify(function () {
            return fakeInputClient.keyRemaps["RALT"] === undefined
        })
        shoot("wide-inputs.png")
    }

    // Settings follows the same background and accent as the shell.
    function test_colorSchemeColorsPages() {
        clickRow("shell")
        tryVerify(function () { return findChild(detailPage(), "colorSchemeCombo") !== null })
        verify(!Theme.neutralSurfaces)
        const darkBackground = Theme.background.toString()
        const darkSurface = Theme.surface.toString()
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, darkBackground))
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.textColor, Theme.text))
        verify(!Qt.colorEqual(detailPage().Kirigami.Theme.textColor, Theme.accentText))
        verify(Qt.colorEqual(appWin.palette.window, darkBackground))
        fakeShellClient.colorScheme = "light"
        verify(!Theme.dark)
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, Theme.background))
        verify(!Qt.colorEqual(detailPage().Kirigami.Theme.backgroundColor, darkBackground))
        verify(Qt.colorEqual(appWin.palette.window, Theme.background))
        const lightBackground = Theme.background.toString()
        const lightSurface = Theme.surface.toString()
        const purple = Theme.accent.toString()
        fakeShellClient.mainColor = "blue"
        verify(Qt.colorEqual(detailPage().Kirigami.Theme.highlightColor, Theme.accent))
        verify(!Qt.colorEqual(Theme.accent, purple))
        verify(!Qt.colorEqual(Theme.background, lightBackground))
        verify(!Qt.colorEqual(Theme.surface, lightSurface))
        fakeShellClient.colorScheme = "dark"
        verify(!Qt.colorEqual(Theme.background, darkBackground))
        verify(!Qt.colorEqual(Theme.surface, darkSurface))
        fakeShellClient.mainColor = "purple"
    }

    function test_shellStyle() {
        clickRow("shell")
        const row = findChild(sidebar(), "categoryRow-shell")
        const idle = findChild(sidebar(), "categoryRow-display")
        verify(Qt.colorEqual(row.background.color, Theme.accent))
        verify(Qt.colorEqual(idle.background.color, "transparent"))
        const combo = findChild(detailPage(), "colorSchemeCombo")
        compare(combo.background.radius, Theme.controlRadius)
        compare(combo.palette.mid.a, 0)
        compare(combo.background.border.width, 0)
        combo.popup.open()
        tryCompare(combo.popup, "opened", true)
        compare(combo.popup.background.radius, Theme.panelRadius)
        verify(Qt.colorEqual(combo.popup.background.color, Theme.background))
        compare(combo.popup.padding, Theme.menuPadding)
        const currentItem = combo.popup.contentItem.itemAtIndex(combo.currentIndex)
        verify(currentItem !== null && currentItem.text.startsWith("✓  "), currentItem ? currentItem.text : "null")
        verify(currentItem.Accessible.selected)
        combo.popup.close()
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
        const slider = findChild(detailPage(), "launcherTransparencySlider")
        const controls = findChild(detailPage(), "controlsTransparencySlider")
        verify(slider && controls)
        compare(slider.value, 12)
        slider.value = 35
        slider.moved()
        compare(fakeShellClient.transparency.launcher, 35)
        compare(controls.value, 12)
        fakeShellClient.setTransparency("launcher", 12)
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
        mouseClick(findChild(dialog.footer, "confirmMove"))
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
        mouseClick(findChild(dialog.footer, "confirmMove"))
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

    function test_selectPowerWide() {
        clickRow("power")
        let button = null
        let lid = null
        tryVerify(function () {
            button = findChild(detailPage(), "powerButtonCombo")
            lid = findChild(detailPage(), "lidCloseCombo")
            return button !== null && lid !== null
        })
        verify(button.visible)
        verify(lid.visible)
        compare(button.currentValue, "system")
        compare(lid.currentValue, "system")
        compare(button.count, 2)
        compare(lid.count, 3)
        button.currentIndex = 1
        button.activated(button.currentIndex)
        tryCompare(fakePowerClient, "powerButtonAction", "screen_off")
        lid.currentIndex = 2
        lid.activated(lid.currentIndex)
        tryCompare(fakePowerClient, "lidCloseAction", "ignore")
        // A value changed elsewhere (daemon signal) shows up in the combo.
        fakePowerClient.lidCloseAction = "screen_off"
        tryCompare(lid, "currentValue", "screen_off")
        const timeout = findChild(detailPage(), "screenOffTimeoutCombo")
        verify(timeout !== null)
        compare(timeout.currentValue, 0)
        timeout.currentIndex = 3
        timeout.activated(timeout.currentIndex)
        tryCompare(fakePowerClient, "screenOffTimeout", 300)
        const autoSuspend = findChild(detailPage(), "autoSuspendTimeoutCombo")
        verify(autoSuspend !== null)
        compare(autoSuspend.currentValue, 0)
        autoSuspend.currentIndex = 4
        autoSuspend.activated(autoSuspend.currentIndex)
        tryCompare(fakePowerClient, "autoSuspendTimeout", 600)
        const batteryPct = findChild(detailPage(), "showBatteryPercentageSwitch")
        verify(batteryPct !== null)
        verify(batteryPct.checked)
        batteryPct.checked = false
        batteryPct.clicked()
        tryCompare(fakePowerClient, "showBatteryPercentage", false)
        shoot("wide-power.png")
    }

    function test_narrowPowerDetail() {
        goNarrow()
        const powerRow = findChild(sidebar(), "categoryRow-power")
        verify(powerRow !== null)
        tryVerify(() => powerRow.mapToItem(appWin.contentItem, 0, powerRow.height).y <= appWin.height)
        clickRow("power")
        tryVerify(function () {
            return appWin.detailOpen
        })
        tryVerify(function () {
            const combo = findChild(detailPage(), "powerButtonCombo")
            return combo !== null && combo.visible
        })
        verify(findChild(detailPage(), "lidCloseCombo") !== null)
        pressBack()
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

    function openNetworkPage() {
        clickRow("network")
        tryCompare(detailPage(), "objectName", "networkPage")
    }

    function test_backButtonIsAnIcon() {
        goNarrow()
        clickRow("shell")
        const back = findBack()
        verify(back.icon.source.toString().endsWith("arrow_back.svg"))
        pressBack()
    }

    function test_networkLists() {
        openNetworkPage()
        // Saved connections, Plasma's included, and the networks to add.
        let saved = null
        tryVerify(function () {
            saved = findChild(detailPage(), "connection-u-home")
            return saved !== null
        })
        verify(findChild(detailPage(), "connection-u-wired") !== null)
        verify(findChild(detailPage(), "newNetwork-Corp") !== null)
        verify(findChild(detailPage(), "newNetwork-Home") === null)
        verify(fakeNetwork.calls.indexOf("RequestScan") >= 0)
        verify(findChild(detailPage(), "networkRescan").icon.source.toString().endsWith("refresh.svg"))
        shoot("wide-network.png")
    }

    function test_networkEditConnection() {
        openNetworkPage()
        let saved = null
        tryVerify(function () {
            saved = findChild(detailPage(), "connection-u-home")
            return saved !== null
        })
        saved.clicked()
        let name = null
        tryVerify(function () {
            name = findChild(detailPage(), "connectionName")
            return name !== null && name.visible
        })
        compare(name.text, "Home")
        compare(findChild(detailPage(), "currentIpv4").text.split("\n")[0], "192.168.0.5/24")
        compare(findChild(detailPage(), "connectionSecurity").currentValue, "psk")
        compare(findChild(detailPage(), "connectionPasswordStorage").currentValue, "user")
        shoot("wide-network-edit.png")
        // Typing a new name and applying sends the whole form.
        name.text = "Home 5G"
        name.textEdited()
        const priority = findChild(detailPage(), "connectionPriority")
        priority.value = 5
        priority.valueModified()
        findChild(detailPage(), "connectionSave").clicked()
        const update = fakeNetwork.calls.find(each => each.startsWith("UpdateConnection:u-home:"))
        verify(update !== undefined)
        const sent = JSON.parse(update.substring("UpdateConnection:u-home:".length))
        compare(sent.name, "Home 5G")
        compare(sent.priority, 5)
        // No password typed: none is sent, so the saved one stays.
        verify(sent.password === undefined)
        verify(findChild(detailPage(), "connectionSaving").visible)
        fakeNetwork.daemonSignal("ConnectionUpdateFinished", ["u-home", ""])
        verify(!findChild(detailPage(), "connectionSaving").visible)
        // An error from the daemon is shown.
        findChild(detailPage(), "connectionSave").clicked()
        fakeNetwork.daemonSignal("ConnectionUpdateFinished", ["u-home", "Insufficient privileges"])
        const message = findChild(detailPage(), "connectionError")
        verify(message.visible)
        compare(message.text, "Insufficient privileges")
    }

    function test_networkRevealPassword() {
        openNetworkPage()
        tryVerify(function () { return findChild(detailPage(), "connection-u-home") !== null })
        findChild(detailPage(), "connection-u-home").clicked()
        let reveal = null
        tryVerify(function () {
            reveal = findChild(detailPage(), "connectionPasswordReveal")
            return reveal !== null && reveal.visible
        })
        const field = findChild(detailPage(), "connectionPassword")
        compare(field.echoMode, TextInput.Password)
        reveal.toggle()
        reveal.toggled()
        compare(field.echoMode, TextInput.Normal)
        tryCompare(field, "text", "hunter22")
        // The shown password is not sent back unless it was changed.
        fakeNetwork.calls = []
        findChild(detailPage(), "connectionSave").clicked()
        const update = fakeNetwork.calls.find(each => each.startsWith("UpdateConnection:u-home:"))
        verify(JSON.parse(update.substring("UpdateConnection:u-home:".length)).password === undefined)
    }

    function test_networkForget() {
        openNetworkPage()
        tryVerify(function () { return findChild(detailPage(), "connection-u-home") !== null })
        findChild(detailPage(), "connection-u-home").clicked()
        let forget = null
        tryVerify(function () {
            forget = findChild(detailPage(), "connectionForget")
            return forget !== null && forget.visible
        })
        verify(forget.icon.source.toString().endsWith("delete.svg"))
        forget.clicked()
        const dialog = findChild(detailPage(), "forgetDialog")
        tryCompare(dialog, "opened", true)
        dialog.accept()
        verify(fakeNetwork.calls.indexOf("ForgetConnection:u-home") >= 0)
        tryVerify(function () { return !detailPage().editing })
    }

    function test_networkAddEnterprise() {
        openNetworkPage()
        tryVerify(function () { return findChild(detailPage(), "newNetwork-Corp") !== null })
        findChild(detailPage(), "newNetwork-Corp").clicked()
        let security = null
        tryVerify(function () {
            security = findChild(detailPage(), "connectionSecurity")
            return security !== null && security.visible
        })
        compare(security.currentValue, "eap")
        verify(findChild(detailPage(), "connectionEapMethod").visible)
        const identity = findChild(detailPage(), "connectionIdentity")
        identity.text = "me@corp"
        identity.textEdited()
        const password = findChild(detailPage(), "connectionPassword")
        password.text = "secret"
        password.textEdited()
        shoot("wide-network-add.png")
        findChild(detailPage(), "connectionSave").clicked()
        const add = fakeNetwork.calls.find(each => each.startsWith("AddWifiConnection:"))
        const sent = JSON.parse(add.substring("AddWifiConnection:".length))
        compare(sent.ssid, "Corp")
        compare(sent.security, "eap")
        compare(sent.identity, "me@corp")
        compare(sent.password, "secret")
        // Once NetworkManager has it, the editor shows the saved connection.
        fakeNetwork.daemonSignal("ConnectionUpdateFinished", ["u-new", ""])
        compare(detailPage().editUuid, "u-new")
    }

    function test_networkStartArguments() {
        appWin.startPage = "network"
        appWin.startNewWifi = "Corp"
        appWin.currentCategory = "network"
        appWin.rebuildPages()
        tryCompare(detailPage(), "objectName", "networkPage")
        tryVerify(function () { return detailPage().newNetwork !== null })
        compare(detailPage().newNetwork.ssid, "Corp")
        compare(appWin.startNewWifi, "")
        appWin.startPage = ""
    }

    function test_bluetoothPage() {
        clickRow("bluetooth")
        tryCompare(detailPage(), "objectName", "bluetoothPage")
        let keyboard = null
        tryVerify(function () {
            keyboard = findChild(detailPage(), "device-AA")
            return keyboard !== null
        })
        verify(fakeBluetooth.calls.indexOf("StartDiscovery") >= 0)
        compare(findChild(detailPage(), "bluetoothAdapterName").text, "pane-tablet")
        compare(findChild(keyboard, "deviceStatus").text, "Connected \u00B7 Battery 70%")
        const more = findChild(keyboard, "deviceMore")
        more.toggle()
        more.toggled()
        const details = findChild(detailPage(), "deviceDetails")
        verify(details.visible)
        const trusted = findChild(details, "deviceTrusted")
        verify(trusted.checked)
        trusted.toggle()
        trusted.toggled()
        verify(fakeBluetooth.calls.indexOf("SetTrusted:AA:false") >= 0)
        const name = findChild(details, "deviceName")
        compare(name.text, "Keyboard")
        name.text = "My Keyboard"
        findChild(details, "deviceRename").clicked()
        verify(fakeBluetooth.calls.indexOf("SetDeviceName:AA:My Keyboard") >= 0)
        const speaker = findChild(detailPage(), "device-BB")
        const pair = findChild(speaker, "deviceConnect")
        compare(pair.text, "Pair")
        pair.clicked()
        verify(fakeBluetooth.calls.indexOf("Pair:BB") >= 0)
        shoot("wide-bluetooth.png")
    }

    function test_soundPage() {
        clickRow("sound")
        tryCompare(detailPage(), "objectName", "soundPage")
        let headphones = null
        tryVerify(function () {
            headphones = findChild(detailPage(), "sound-sink2")
            return headphones !== null
        })
        const choose = findChild(headphones, "soundDefault")
        verify(!choose.checked)
        choose.toggle()
        choose.toggled()
        verify(fakeAudio.calls.indexOf("SetDefaultDevice:sink2") >= 0)
        const mic = findChild(detailPage(), "sound-source1")
        verify(findChild(mic, "soundMute").checked)
        compare(findChild(mic, "soundVolume").value, 0.25)
        const volume = findChild(findChild(detailPage(), "sound-sink1"), "soundVolume")
        volume.value = 0.75
        volume.moved()
        verify(fakeAudio.calls.indexOf("SetVolume:sink1:0.75") >= 0)
        shoot("wide-sound.png")
    }

    function test_brightnessPage() {
        clickRow("brightness")
        tryCompare(detailPage(), "objectName", "brightnessPage")
        let panel = null
        tryVerify(function () {
            panel = findChild(detailPage(), "brightness-eDP-1")
            return panel !== null
        })
        const level = findChild(panel, "brightnessLevel")
        compare(level.value, 0.4)
        level.value = 0.8
        level.moved()
        verify(fakeBrightness.calls.indexOf("SetBrightness:eDP-1:0.8") >= 0)
    }

    function test_defaultApplications() {
        clickRow("default-apps")
        const page = detailPage()
        tryCompare(page, "busy", false)
        const picker = findChild(page, "app-text/plain")
        compare(picker.count, 2)
        verify(picker.enabled)
        compare(picker.currentText, "First")
        picker.activated(1)
        tryCompare(picker, "currentText", "Second")
        tryCompare(page, "busy", false)
        compare(page.error, "")
        picker.activated(0)
        tryCompare(page, "busy", false)
        verify(page.error.length > 0)
        compare(picker.currentText, "Second")
        const types = findChild(page, "mimeTypePicker")
        types.activated(0)
        tryCompare(page, "busy", false)
        compare(page.selectedType, "image/png")
        compare(findChild(page, "single-image/png").count, 1)
    }

    function test_sidebarGroupsEntriesUnderSectionHeaders() {
        const expectedGroups = [
            { header: "Input & Output", rows: ["display", "inputs", "sound", "brightness"] },
            { header: "Network", rows: ["network", "bluetooth"] },
            { header: "Shell Behavior", rows: ["shell", "shortcuts", "default-apps", "lock"] },
            { header: "Power", rows: ["power"] }
        ]
        let lastY = -1
        for (const group of expectedGroups) {
            const header = findChild(sidebar(), "sectionHeader-" + group.header)
            verify(header !== null, "missing section header " + group.header)
            compare(header.text, group.header)
            verify(header.y > lastY, "section header out of order: " + group.header)
            lastY = header.y
            for (const id of group.rows) {
                const row = findChild(sidebar(), "categoryRow-" + id)
                verify(row !== null, "missing category row " + id)
                verify(row.y > lastY, "category row out of order: " + id)
                lastY = row.y
            }
        }
    }
}
