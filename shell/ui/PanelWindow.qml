// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

Window {
    id: panel
    property int barHeight: 44
    readonly property color shellBackground: Theme.background
    width: 360
    height: Math.max(1, Screen.height - barHeight)
    visible: false
    color: Theme.panelBackground
    flags: Qt.FramelessWindowHint
    // Roles as the Basic style draws them: checked buttons and the slider
    // fill use dark, their text brightText; mid is blended in on press;
    // light and midlight are list row (hover, pressed) and slider groove
    // backgrounds. highlight is the keyboard focus colour: the outline of
    // buttons and slider handles, and the text colour of focused flat and
    // tool buttons, so it is the main colour's light shade. Checked toggles
    // set their own focus and pressed colours (ControlPanel.qml), and text
    // fields set their selection colours (main colour with textOnAccent),
    // because highlight with highlightedText would make selected text
    // unreadable; a new text field must do the same.
    // Text roles are set per colour group: a bare palette.text binding
    // writes every group again when the theme changes, which would wipe
    // out the dimmed disabled colour.
    palette.window: Theme.background
    palette.base: Theme.surface
    palette.alternateBase: Theme.surface
    palette.button: Theme.surface
    palette.brightText: Theme.textOnAccent
    palette.dark: Theme.accent
    palette.mid: Theme.surfacePressed
    palette.midlight: Theme.surfacePressed
    palette.light: Theme.surfaceHover
    palette.shadow: Theme.shadow
    palette.highlight: Theme.accentText
    palette.highlightedText: Theme.text
    palette.placeholderText: Theme.textSecondary
    palette.toolTipBase: Theme.surface
    palette.toolTipText: Theme.text
    palette.link: Theme.accentText
    palette.active.windowText: Theme.text
    palette.active.text: Theme.text
    palette.active.buttonText: Theme.text
    palette.inactive.windowText: Theme.text
    palette.inactive.text: Theme.text
    palette.inactive.buttonText: Theme.text
    palette.disabled.windowText: Theme.textDisabled
    palette.disabled.text: Theme.textDisabled
    palette.disabled.buttonText: Theme.textDisabled
    function dismiss() { hide() }
    Shortcut { sequence: "Escape"; onActivated: panel.dismiss() }
}
