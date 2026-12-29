// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Templates as T

Rectangle {
    required property T.AbstractButton control
    property bool selected: control.checked
    property bool filled: false
    property bool highlighted: false
    implicitHeight: 40
    radius: Theme.controlRadius
    color: {
        if (selected)
            return control.down ? Theme.accentPressed : control.hovered ? Theme.accentHover : Theme.accent
        const pressed = control.enabled && control.down
        const hovered = control.enabled && (control.hovered || highlighted)
        return filled && !pressed && !hovered ? Theme.surface : Theme.buttonColor(pressed, hovered)
    }
    border.width: control.visualFocus ? 2 : 0
    border.color: Theme.focusRing
}
