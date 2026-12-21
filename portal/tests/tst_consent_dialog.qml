// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtTest
import "../ui" as PortalUi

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
        property bool allowTouch: false
        property bool allowPersist: true
        property var monitors: [{ id: "eDP-1", label: "eDP-1 (1920x1080)" }]
        property var windows: [{ id: "win-1", label: "Terminal", appId: "foot" }]
        property bool acceptedCalled: false
        property bool rejectedCalled: false
        property string acceptedKind: ""
        property string acceptedTarget: ""
        signal changed()
        function accept(kind, target, label, kb, ptr, touch, rem) {
            acceptedCalled = true
            acceptedKind = kind
            acceptedTarget = target
        }
        function reject() { rejectedCalled = true }
    }

    PortalUi.ConsentDialog {
        id: dialog
        controller: fakeController
        width: 640
        height: 480
    }

    TestCase {
        name: "ConsentDialog"
        when: windowShown

        function test_acceptsDefaultMonitor() {
            fakeController.acceptedCalled = false
            dialog.resetSelection()
            const allowButton = findChild(dialog, "allowButton")
            verify(allowButton !== null)
            verify(allowButton.enabled)
            allowButton.clicked()
            verify(fakeController.acceptedCalled)
            compare(fakeController.acceptedKind, "monitor")
            compare(fakeController.acceptedTarget, "eDP-1")
        }

        function test_cancelCallsReject() {
            fakeController.rejectedCalled = false
            const cancelButton = findChild(dialog, "cancelButton")
            verify(cancelButton !== null)
            cancelButton.clicked()
            verify(fakeController.rejectedCalled)
        }
    }
}
