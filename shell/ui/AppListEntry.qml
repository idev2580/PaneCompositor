// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppTile {
    id: entry
    listMode: true
    implicitHeight: Math.max(72, details.implicitHeight + 24)
    contentItem: RowLayout {
        spacing: 16
        // Let Qt resolve themed and file icons using the same icon API as tiles.
        ToolButton {
            icon.name: entry.app.iconName
            icon.source: entry.app.iconSource
            icon.color: "transparent"
            display: AbstractButton.IconOnly
            icon.width: 36
            icon.height: 36
            background: null
            enabled: false
            palette.disabled.buttonText: Theme.text
            Layout.preferredWidth: 44
            Layout.preferredHeight: 44
            Accessible.ignored: true
        }
        ColumnLayout {
            id: details
            Layout.fillWidth: true
            spacing: 4
            Label {
                text: entry.app.name
                font.pixelSize: 17
                color: Theme.text
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label {
                objectName: "applicationDescription"
                text: entry.app.description || ""
                visible: text.length > 0
                font.pixelSize: 13
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
    }
    Accessible.description: app.description || ""
}
