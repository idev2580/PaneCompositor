// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: panel
    spacing: Theme.menuPadding
    property date now: new Date()
    property date month: now
    function reset() {
        now = new Date()
        month = now
    }
    function step(delta) {
        month = new Date(month.getFullYear(), month.getMonth() + delta, 1)
    }
    Timer {
        running: panel.visible
        interval: 1000
        repeat: true
        onTriggered: panel.now = new Date()
    }
    ColumnLayout {
        Layout.preferredWidth: parent.width * 0.34
        Layout.fillWidth: true
        Label {
            objectName: "panelTime"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: Qt.formatTime(panel.now, "HH:mm:ss")
            font.pixelSize: 36
            fontSizeMode: Text.HorizontalFit
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: Qt.formatDate(panel.now, "yyyy-MM-dd ddd")
            fontSizeMode: Text.HorizontalFit
            color: Theme.textSecondary
        }
    }
    Rectangle { implicitWidth: 1; Layout.fillHeight: true; color: Theme.border }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: parent.width * 0.6
        RowLayout {
            ShellToolButton {
                text: "‹"
                Accessible.name: qsTr("Previous month")
                onClicked: panel.step(-1)
            }
            ShellToolButton {
                Layout.fillWidth: true
                text: Qt.formatDate(panel.month, "MMMM yyyy")
                Accessible.name: qsTr("Today")
                onClicked: panel.reset()
            }
            ShellToolButton {
                objectName: "nextMonth"
                text: "›"
                Accessible.name: qsTr("Next month")
                onClicked: panel.step(1)
            }
        }
        DayOfWeekRow { Layout.fillWidth: true }
        MonthGrid {
            objectName: "calendar"
            Layout.fillWidth: true
            Layout.fillHeight: true
            month: panel.month.getMonth()
            year: panel.month.getFullYear()
            delegate: Rectangle {
                required property var model
                radius: Theme.controlRadius
                color: model.today ? Theme.accent : "transparent"
                Label {
                    anchors.centerIn: parent
                    text: parent.model.day
                    color: parent.model.today ? Theme.textOnAccent :
                        parent.model.month === panel.month.getMonth() ? Theme.text : Theme.textDisabled
                }
            }
        }
    }
}
