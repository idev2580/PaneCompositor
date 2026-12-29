// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtTest
import "../ui" as PortalUi
import "../../osk/tests/ButtonInput.js" as Input

Item {
    width: 640
    height: 480

    QtObject {
        id: fakeController
        property bool active: true
        property string mode: "remotedesktop"
        property string appId: "com.example.Agent"
        property bool askScreenCast: true
        property bool allowMonitors: true
        property bool allowWindows: true
        property bool askRemoteDesktop: true
        property bool allowKeyboard: true
        property bool allowPointer: true
        property bool allowTouch: true
        property bool allowPersist: true
        property var monitors: [{ id: "eDP-1", label: "eDP-1 (1920x1080)" }]
        property var windows: [{ id: "win-1", label: "Terminal", appId: "foot" }]
        property int accepts: 0
        property int rejects: 0
        property string acceptedKind: ""
        property string acceptedTarget: ""
        signal changed()
        function accept(kind, target, label, kb, ptr, touch, rem) {
            ++accepts
            acceptedKind = kind
            acceptedTarget = target
        }
        function reject() { ++rejects }
    }

    PortalUi.ConsentDialog {
        id: dialog
        controller: fakeController
        width: 640
        height: 800
        visible: true
    }

    TestCase {
        id: test
        name: "ConsentDialog"
        when: windowShown

        SignalSpy { id: clicks; signalName: "clicked" }
        SignalSpy { id: contexts; signalName: "contextRequested" }

        function test_controls_data() {
            return ["monitorTabButton", "windowTabButton", "keyboardCheck", "pointerCheck",
                    "touchCheck", "rememberCheck", "cancelButton", "allowButton",
                    "monitor0", "monitor1", "window0", "window1", "noDevices", "noSources",
                    "capture"].map(tag => ({ tag }))
        }

        function test_controls(row) {
            const name = row.tag
            const disabled = name === "noDevices" || name === "noSources"
            const source = /^(monitor|window)[01]$/.test(name)
            const index = source ? Number(name.slice(-1)) : 0
            const kind = name === "monitorTabButton" || (source && name.startsWith("window"))
                ? "window" : "monitor"
            fakeController.mode = name === "capture" ? "screenshot" : "remotedesktop"
            fakeController.askScreenCast = fakeController.askRemoteDesktop = name !== "capture"
            fakeController.monitors = name === "noSources" ? [] :
                [{ id: "eDP-1", label: "Laptop" }, { id: "DP-1", label: "External" }]
            fakeController.windows = [{ id: "win-1", label: "Terminal" }, { id: "win-2", label: "Files" }]
            function prepare() {
                fakeController.accepts = fakeController.rejects = 0
                dialog.resetSelection()
                dialog.selectedKind = kind
                dialog.selectedIndex = source ? 1 - index : 0
                if (name === "noDevices")
                    dialog.grantKeyboard = dialog.grantPointer = dialog.grantTouch = false
                const list = findChild(dialog.contentItem, "sourceList")
                if (source) tryVerify(() => list.itemAtIndex(index) !== null)
                const item = source ? list.itemAtIndex(index) : findChild(dialog.contentItem,
                    disabled || name === "capture" ? "allowButton" : name)
                verify(item !== null, name)
                clicks.target = item
                clicks.clear()
                return item
            }
            function check(left) {
                compare(clicks.count, left ? 1 : 0)
                const accepted = left && (name === "allowButton" || name === "capture")
                compare(fakeController.accepts, accepted ? 1 : 0)
                compare(fakeController.rejects, left && name === "cancelButton" ? 1 : 0)
                if (accepted) {
                    compare(fakeController.acceptedKind, "monitor")
                    compare(fakeController.acceptedTarget, "eDP-1")
                }
                compare(dialog.selectedKind, left && name.endsWith("TabButton")
                    ? (kind === "monitor" ? "window" : "monitor") : kind)
                compare(dialog.selectedIndex, source ? (left ? index : 1 - index) : 0)
                compare(dialog.grantKeyboard, name !== "noDevices" && !(left && name === "keyboardCheck"))
                compare(dialog.grantPointer, name !== "noDevices" && !(left && name === "pointerCheck"))
                compare(dialog.grantTouch, name !== "noDevices" && !(left && name === "touchCheck"))
                compare(dialog.rememberCheck, !(left && name === "rememberCheck"))
            }
            Input.exercise(test, prepare, check, !disabled, contexts)
        }
    }
}
