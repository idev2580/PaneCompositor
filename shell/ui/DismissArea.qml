import QtQuick

MouseArea {
    id: area
    signal dismissed()
    readonly property var platformHints: Qt.styleHints
    property point pressPosition: Qt.point(0, 0)
    onPressed: function(mouse) { pressPosition = Qt.point(mouse.x, mouse.y) }
    onClicked: function(mouse) {
        const dx = mouse.x - pressPosition.x
        const dy = mouse.y - pressPosition.y
        const threshold = area.platformHints.startDragDistance
        if (dx * dx + dy * dy <= threshold * threshold) area.dismissed()
    }
}
