// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

AppTile {
    id: tile
    reorderable: true
    signal reorderStarted(point position)
    signal reorderMoved(point position)
    signal reorderFinished()
    signal reorderCanceled()
    property bool reordering: false
    property point origin
    property bool moved: false
    property bool suppressClick: false
    // Before the hold threshold Flickable can steal the gesture for scrolling.
    // Once armed, the contact stays with this tile until release or cancellation.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        preventStealing: tile.reordering
        onPressed: { tile.suppressClick = false; tile.held = false }
        onPressAndHold: function(mouse) {
            tile.suppressClick = true
            tile.held = true
            tile.origin = Qt.point(mouse.x, mouse.y)
            tile.moved = false
            tile.reordering = true
            tile.reorderStarted(Qt.point(mouse.x, mouse.y))
        }
        onPositionChanged: function(mouse) {
            if (!tile.reordering) return
            if (Math.hypot(mouse.x - tile.origin.x, mouse.y - tile.origin.y) >= Qt.styleHints.startDragDistance)
                tile.moved = true
            tile.reorderMoved(Qt.point(mouse.x, mouse.y))
        }
        onReleased: {
            if (tile.reordering) {
                tile.reordering = false
                if (tile.moved) tile.reorderFinished()
                else {
                    tile.reorderCanceled()
                    tile.openMenu()
                }
            }
        }
        onCanceled: {
            if (tile.reordering) {
                tile.reordering = false
                tile.reorderCanceled()
            }
        }
        onClicked: { if (!tile.suppressClick) tile.clicked() }
    }
}
