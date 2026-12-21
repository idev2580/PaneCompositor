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
    icon.source: "qrc:/pane/icons/power_settings_new.svg"
    icon.color: power.palette.buttonText
    icon.width: 18
    icon.height: 18
    enabled: !session.busy
    onClicked: powerOptions.open()
    Menu {
        id: powerOptions
        objectName: "powerMenu"
        y: power.height
        MenuItem {
            objectName: "logoutAction"
            text: qsTr("Log out")
            icon.source: "qrc:/pane/icons/logout.svg"
            icon.color: palette.buttonText
            icon.width: 18
            icon.height: 18
            onTriggered: { powerOptions.close(); Qt.callLater(function() { power.confirmationRequested("logout") }) }
        }
        MenuItem {
            objectName: "suspendAction"
            text: qsTr("Suspend")
            icon.source: "qrc:/pane/icons/bedtime.svg"
            icon.color: palette.buttonText
            icon.width: 18
            icon.height: 18
            onTriggered: power.session.request("suspend")
        }
        MenuSeparator { }
        MenuItem {
            objectName: "rebootAction"
            text: qsTr("Restart")
            icon.source: "qrc:/pane/icons/restart_alt.svg"
            icon.color: palette.buttonText
            icon.width: 18
            icon.height: 18
            onTriggered: { powerOptions.close(); Qt.callLater(function() { power.confirmationRequested("reboot") }) }
        }
        MenuItem {
            objectName: "poweroffAction"
            text: qsTr("Power off")
            icon.source: "qrc:/pane/icons/power_settings_new.svg"
            icon.color: palette.buttonText
            icon.width: 18
            icon.height: 18
            onTriggered: { powerOptions.close(); Qt.callLater(function() { power.confirmationRequested("poweroff") }) }
        }
    }
}
