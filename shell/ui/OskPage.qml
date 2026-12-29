// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// On-screen keyboard mode selector inside the control panel.
ColumnLayout {
    id: oskPage
    required property var osk
    signal backRequested()
    spacing: 8

    readonly property var modes: [
        {
            mode: "disabled",
            title: qsTr("Disabled"),
            description: qsTr("Never show the on-screen keyboard.")
        },
        {
            mode: "auto",
            title: qsTr("Auto (No physical keyboard)"),
            description: qsTr("Show on text input only when no physical keyboard is connected.")
        },
        {
            mode: "enabled",
            title: qsTr("Enabled"),
            description: qsTr("Show whenever a text field requests input.")
        },
        {
            mode: "pinned",
            title: qsTr("Always Shown"),
            description: qsTr("Keep the on-screen keyboard fixed on screen.")
        }
    ]

    RowLayout {
        Layout.fillWidth: true
        ShellToolButton {
            filled: true
            objectName: "oskBackButton"
            icon.source: "qrc:/pane/icons/arrow_back.svg"
            display: AbstractButton.IconOnly
            text: qsTr("Back")
            ShellToolTip {}
            onClicked: oskPage.backRequested()
        }
        Label {
            text: qsTr("On-Screen Keyboard")
            font.bold: true
            Layout.fillWidth: true
        }
    }

    Label {
        objectName: "oskPhysicalKeyboardStatus"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        font.pixelSize: 12
        color: Theme.textSecondary
        text: oskPage.osk.hasPhysicalKeyboard
            ? qsTr("Physical keyboard detected.")
            : qsTr("No physical keyboard detected.")
    }

    ListView {
        objectName: "oskModeList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 6
        model: oskPage.modes

        delegate: ShellItemDelegate {
            id: modeRow
            required property var modelData
            readonly property bool selected: oskPage.osk.mode === modelData.mode

            objectName: "oskMode-" + modelData.mode
            width: ListView.view.width
            highlighted: selected
            background: ShellButtonBackground { control: modeRow; selected: modeRow.selected }
            onClicked: oskPage.osk.setMode(modelData.mode)

            contentItem: RowLayout {
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: modeRow.modelData.title
                        font.bold: modeRow.selected
                        color: modeRow.selected ? Theme.textOnAccent : Theme.text
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.pixelSize: 11
                        text: modeRow.modelData.description
                        color: modeRow.selected ? Theme.textOnAccent : Theme.textSecondary
                    }
                }
                IconImage {
                    visible: modeRow.selected
                    source: "qrc:/pane/icons/check.svg"
                    sourceSize: Qt.size(18, 18)
                    color: Theme.textOnAccent
                }
            }
        }
    }
}
