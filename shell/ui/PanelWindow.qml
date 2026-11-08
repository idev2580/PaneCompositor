import QtQuick

Window {
    id: panel
    property int barHeight: 44
    readonly property color shellBackground: "#181a20"
    width: 360
    height: Math.max(1, Screen.height - barHeight)
    visible: false
    color: "#f0181a20"
    flags: Qt.FramelessWindowHint
    palette.window: "#181a20"
    palette.windowText: "#f5f6f7"
    palette.base: "#242730"
    palette.text: "#f5f6f7"
    palette.button: "#30343e"
    palette.buttonText: "#f5f6f7"
    palette.highlight: "#517dbd"
    function dismiss() { hide() }
    Shortcut { sequence: "Escape"; onActivated: panel.dismiss() }
}
