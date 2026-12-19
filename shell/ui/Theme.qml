pragma Singleton
import QtQuick

// Colour scheme of the shell (requirement 23,
// prompts/prompt-20261220-051827-color-scheme.md).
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
            accent: "#8b5cf6", accentHover: "#9b72f8", accentPressed: "#7444e6", textOnAccent: "#ffffff",
            accentText: "#c4b5fd", tileBorder: "#33ffffff", error: "#ff7a93"
        },
        "dark-blue": {
            background: "#0e1630", surface: "#1a2a52", surfaceHover: "#243866", surfacePressed: "#2f467d",
            border: "#2affffff", text: "#f2f7ff", textSecondary: "#b5c9ee", textDisabled: "#7b8bad",
            accent: "#3b82f6", accentHover: "#5694f7", accentPressed: "#2667dc", textOnAccent: "#ffffff",
            accentText: "#93c5fd", tileBorder: "#33ffffff", error: "#ff7a93"
        },
        "light-purple": {
            background: "#f6f2ff", surface: "#e8e0ff", surfaceHover: "#dbd0fd", surfacePressed: "#ccbdf8",
            border: "#24291f5a", text: "#1c1433", textSecondary: "#5b4e82", textDisabled: "#a39ac0",
            accent: "#7c3aed", accentHover: "#8b51f0", accentPressed: "#6a27d6", textOnAccent: "#ffffff",
            accentText: "#6d28d9", tileBorder: "#30291f5a", error: "#c8193c"
        },
        "light-blue": {
            background: "#f1f6ff", surface: "#dfe9ff", surfaceHover: "#cfdefd", surfacePressed: "#bdd1f8",
            border: "#24132a57", text: "#0e1a33", textSecondary: "#46587e", textDisabled: "#97a5c2",
            accent: "#2563eb", accentHover: "#3b76f0", accentPressed: "#1d4fc8", textOnAccent: "#ffffff",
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
    readonly property color accent: current.accent
    readonly property color accentHover: current.accentHover
    readonly property color accentPressed: current.accentPressed
    // Text and icons drawn on the main colour.
    readonly property color textOnAccent: current.textOnAccent
    // Main colour drawn on the background: focus rings, running dots.
    readonly property color accentText: current.accentText
    readonly property color tileBorder: current.tileBorder
    readonly property color focusRing: dark ? "#ffffff" : current.accentText
    readonly property color error: current.error
}
