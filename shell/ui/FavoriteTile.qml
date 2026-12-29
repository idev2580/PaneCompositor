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
    inputArea.onReorderStarted: position => tile.reorderStarted(position)
    inputArea.onReorderMoved: position => tile.reorderMoved(position)
    inputArea.onReorderFinished: tile.reorderFinished()
    inputArea.onReorderCanceled: tile.reorderCanceled()
}
