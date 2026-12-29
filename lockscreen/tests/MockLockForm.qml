// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import "../ui"

LockForm {
    property int submits: 0
    property int switches: 0
    controller: QtObject {
        property string mode: "pin"
        property bool pinAvailable: true
        property bool busy: false
        property var status: ({ battery: -1 })
        property url userIcon: ""
        property string userName: "Demo"
        property string error: ""
        signal attemptChanged()
        function submit(value) { ++submits }
        function setMode(next) { ++switches; mode = next }
    }
}
