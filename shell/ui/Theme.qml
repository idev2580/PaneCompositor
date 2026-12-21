// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma Singleton
import QtQuick

// Colour scheme of the shell (requirement 23,
// docs/design/ColorScheme.md).
// Every shell colour comes from here: a dark and a light scheme, each with
// a purple (default) and a blue main colour. QML files use the named roles
// below and never write colour literals of their own.
QtObject {
    id: theme
    // Dark or light scheme; Main.qml binds it to the colour scheme setting.
    property bool dark: true
    // Main colour, "purple" or "blue"; Main.qml binds it to the setting.
    property string mainColor: "purple"

    readonly property var schemes: ({
        "dark-purple": {
            background: "#17122b", surface: "#2a2150", surfaceHover: "#372c68", surfacePressed: "#46397f",
            border: "#2affffff", text: "#f6f3ff", textSecondary: "#c8bdf0", textDisabled: "#8b81ad",
            accent: "#7c3aed", accentHover: "#6d28d9", accentPressed: "#5b21b6", textOnAccent: "#ffffff",
            accentText: "#c4b5fd", tileBorder: "#33ffffff", error: "#ff7a93"
        },
        "dark-blue": {
            background: "#0e1630", surface: "#1a2a52", surfaceHover: "#243866", surfacePressed: "#2f467d",
            border: "#2affffff", text: "#f2f7ff", textSecondary: "#b5c9ee", textDisabled: "#7b8bad",
            accent: "#2563eb", accentHover: "#1d4ed8", accentPressed: "#1e40af", textOnAccent: "#ffffff",
            accentText: "#93c5fd", tileBorder: "#33ffffff", error: "#ff7a93"
        },
        "light-purple": {
            background: "#f6f2ff", surface: "#e8e0ff", surfaceHover: "#dbd0fd", surfacePressed: "#ccbdf8",
            border: "#24291f5a", text: "#1c1433", textSecondary: "#554a7a", textDisabled: "#7a6f9e",
            accent: "#7c3aed", accentHover: "#6d28d9", accentPressed: "#5b21b6", textOnAccent: "#ffffff",
            accentText: "#6d28d9", tileBorder: "#30291f5a", error: "#c8193c"
        },
        "light-blue": {
            background: "#f1f6ff", surface: "#dfe9ff", surfaceHover: "#cfdefd", surfacePressed: "#bdd1f8",
            border: "#24132a57", text: "#0e1a33", textSecondary: "#46587e", textDisabled: "#6f7f9f",
            accent: "#2563eb", accentHover: "#1d4ed8", accentPressed: "#1e40af", textOnAccent: "#ffffff",
            accentText: "#1d4ed8", tileBorder: "#30132a57", error: "#c8193c"
        }
    })
    readonly property var current: schemes[(dark ? "dark-" : "light-") + (mainColor === "blue" ? "blue" : "purple")]

    // Bar, launcher and panel background (the launcher continues the bar).
    readonly property color background: current.background
    // Panels are slightly see-through over the windows below them.
    readonly property color panelBackground: Qt.alpha(current.background, 0.96)
    // Buttons, chips, list rows and other raised areas.
    readonly property color surface: current.surface
    readonly property color surfaceHover: current.surfaceHover
    readonly property color surfacePressed: current.surfacePressed
    // Thin separators, such as the bar's edge line.
    readonly property color border: current.border
    readonly property color text: current.text
    // Second lines: descriptions, dates, window states.
    readonly property color textSecondary: current.textSecondary
    readonly property color textDisabled: current.textDisabled
    // Main colour: checked toggles, selected tabs, slider fill, app tiles.
    // White text on it is at least 4.5:1 in every scheme; hover and press
    // go darker so they keep that contrast.
    readonly property color accent: current.accent
    readonly property color accentHover: current.accentHover
    readonly property color accentPressed: current.accentPressed
    // Text and icons drawn on the main colour.
    readonly property color textOnAccent: current.textOnAccent
    // Main colour drawn on the background: section headers, links,
    // running dots.
    readonly property color accentText: current.accentText
    readonly property color tileBorder: current.tileBorder
    // Keyboard focus outline of tiles, chips and checked toggles. It must
    // show on the background, on surfaces and on the main colour (at least
    // 3:1), so it is the text colour; focused tiles keep the main colour
    // rather than its darker hover and press shades.
    readonly property color focusRing: current.text
    // Shadow under popups and the dimming behind the authentication dialog.
    readonly property color shadow: "#000000"
    readonly property color scrim: "#99000000"
    readonly property color error: current.error
}
