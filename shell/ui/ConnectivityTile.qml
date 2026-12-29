// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

RowLayout {
    id: tile
    required property string key
    required property string title
    required property string pageTitle
    required property url symbol
    required property bool powered
    required property string detail
    signal powerRequested(bool value)
    signal pageRequested()
    Layout.fillWidth: true
    Layout.fillHeight: false
    Layout.preferredWidth: 1
    spacing: 0

    ShellButton {
        id: toggle
        objectName: tile.key + "Toggle"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 1
        background: ShellButtonBackground {
            control: toggle
            filled: true
            topRightRadius: 0
            bottomRightRadius: 0
        }
        text: tile.title
        checkable: true
        checked: tile.powered
        onToggled: {
            tile.powerRequested(checked)
            // The daemon can refuse a request.
            checked = Qt.binding(() => tile.powered)
        }
        palette.mid: checked ? Theme.accentPressed : Theme.surfacePressed
        palette.highlight: Theme.focusRing
        verticalPadding: 8
        contentItem: Column {
            spacing: 2
            IconImage {
                objectName: tile.key + "ToggleIcon"
                anchors.horizontalCenter: parent.horizontalCenter
                source: tile.symbol
                sourceSize: Qt.size(22, 22)
                color: toggle.checked ? toggle.palette.brightText : toggle.palette.buttonText
            }
            Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: tile.title
                color: toggle.checked ? toggle.palette.brightText : toggle.palette.buttonText
            }
            Label {
                objectName: tile.key + "Detail"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                maximumLineCount: 1
                elide: Text.ElideRight
                font.pixelSize: 11
                text: tile.detail || (tile.powered ? qsTr("On") : qsTr("Off"))
                color: toggle.checked ? toggle.palette.brightText : toggle.palette.buttonText
            }
        }
    }
    Rectangle {
        Layout.preferredWidth: 1
        Layout.fillHeight: true
        color: toggle.visualFocus || arrow.visualFocus ? Theme.focusRing : Theme.textDisabled
    }
    ShellButton {
        id: arrow
        background: ShellButtonBackground {
            control: arrow
            filled: true
            topLeftRadius: 0
            bottomLeftRadius: 0
        }
        objectName: tile.key + "PageButton"
        Layout.fillHeight: true
        Layout.preferredWidth: 40
        text: tile.pageTitle
        display: AbstractButton.IconOnly
        icon.source: "qrc:/pane/icons/chevron_right.svg"
        icon.color: palette.buttonText
        icon.width: 24
        icon.height: 24
        ShellToolTip {}
        onClicked: tile.pageRequested()
    }
}
