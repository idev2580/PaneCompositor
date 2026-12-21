// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Stand-in for DaemonObject (settings daemon object) in the QML tests.
// `replies` maps a method name to its reply value, or to a function of
// the call arguments; every call is recorded in `calls` as
// "Method:arg1:arg2".
QtObject {
    id: fake

    property bool available: true
    property var replies: ({})
    property var calls: []

    signal daemonSignal(string name, var arguments)
    signal replied(string tag, var value, string error)
    signal restarted

    function record(method, args) {
        calls.push([method].concat((args || []).map(each => typeof each === "object" ? JSON.stringify(each) : String(each))).join(":"))
    }
    function call(method, args) {
        record(method, args)
        const reply = replies[method]
        return typeof reply === "function" ? reply(args || []) : reply
    }
    function callLater(tag, method, args) {
        record(method, args)
        const reply = replies[method]
        Qt.callLater(() => fake.replied(tag, typeof reply === "function" ? reply(args || []) : reply, ""))
    }
}
