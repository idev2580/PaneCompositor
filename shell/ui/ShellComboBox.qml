// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls

ComboBox {
    id: combo
    ClickArea {
        anchors.fill: parent
        target: combo
        mode: ClickArea.Combo
    }
    hoverEnabled: true
    palette.buttonText: enabled ? Theme.text : Theme.textDisabled
    palette.dark: Theme.text
    // Basic draws a second frame around the list inside ShellSurface.
    palette.mid: "transparent"
    background: Rectangle {
        implicitWidth: 140
        implicitHeight: 40
        radius: Theme.controlRadius
        color: Theme.buttonColor(combo.enabled && combo.down, combo.enabled && combo.hovered)
        border.width: combo.visualFocus ? 2 : 0
        border.color: Theme.focusRing
    }
    popup.background: ShellSurface {}
    popup.padding: Theme.menuPadding
    popup.height: Math.min(combo.Window.height, popup.contentItem.contentHeight + 2 * Theme.menuPadding)
    popup.width: Math.max(combo.width, 200)
    popup.x: combo.width - popup.width
    delegate: ShellItemDelegate {
        required property int index
        // Attached scroll bars receive pointer events even when faded out.
        readonly property var scroll: ListView.view?.ScrollBar.vertical
        readonly property real gutter: scroll?.visible ? scroll.width : 0
        x: scroll?.x === 0 ? gutter : 0
        width: Math.max(0, combo.popup.availableWidth - gutter)
        readonly property bool current: combo.currentIndex === index
        Accessible.name: combo.textAt(index)
        Accessible.selectable: true
        Accessible.selected: current
        text: (current ? "✓  " : "") + combo.textAt(index)
        palette.text: enabled ? Theme.text : Theme.textDisabled
        palette.highlightedText: enabled ? Theme.text : Theme.textDisabled
        highlighted: combo.highlightedIndex === index
    }
}
