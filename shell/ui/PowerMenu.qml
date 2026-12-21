// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

Button {
    id: power
    required property var session
    signal confirmationRequested(string action)
    objectName: "powerButton"
    text: qsTr("Power")
    icon.name: "system-shutdown"
    icon.color: "transparent"
    enabled: !session.busy
    onClicked: powerOptions.open()
    Menu {
        id: powerOptions
        objectName: "powerMenu"
        y: power.height
        MenuItem {
            objectName: "logoutAction"
            text: qsTr("Log out")
            icon.name: "system-log-out"
            onTriggered: { powerOptions.close(); Qt.callLater(function() { power.confirmationRequested("logout") }) }
        }
        MenuItem {
            objectName: "suspendAction"
            text: qsTr("Suspend")
            icon.name: "system-suspend"
            onTriggered: power.session.request("suspend")
        }
        MenuSeparator { }
        MenuItem {
            objectName: "poweroffAction"
            text: qsTr("Power off")
            icon.name: "system-shutdown"
            onTriggered: { powerOptions.close(); Qt.callLater(function() { power.confirmationRequested("poweroff") }) }
        }
    }
}
