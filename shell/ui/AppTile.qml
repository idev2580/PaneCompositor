// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls

ShellButton {
    id: tile
    hoverEnabled: true
    required property var app
    required property var applications
    required property var windows
    property bool listMode: false
    property bool dragPreview: false
    property bool reorderable: false
    readonly property bool running: { const revision = windows.windows; return windows.isRunning(app.appId) }
    signal launched()
    objectName: "applicationButton"
    text: app.name
    display: listMode ? AbstractButton.TextBesideIcon : AbstractButton.TextUnderIcon
    icon.name: app.iconName
    icon.source: app.iconSource
    icon.color: "transparent"
    icon.width: listMode ? 28 : 48
    icon.height: listMode ? 28 : 48
    implicitWidth: 136
    implicitHeight: listMode ? 52 : 136
    padding: 12
    font.pixelSize: listMode ? 15 : 14
    palette.buttonText: listMode ? Theme.text : Theme.textOnAccent
    background: ShellButtonBackground {
        control: tile
        selected: !tile.listMode && !tile.dragPreview
        filled: true
        border.width: tile.visualFocus ? 2 : 1
        border.color: tile.visualFocus ? Theme.focusRing : Theme.tileBorder
        // Keep the floating drag preview legible over its drop target.
        Rectangle {
            anchors.fill: parent
            visible: tile.dragPreview
            color: Theme.background
            radius: Theme.controlRadius
        }
    }
    onClicked: if (applications.launchId(app.appId)) launched()
    inputArea.mode: reorderable ? ClickArea.Reorder : ClickArea.Normal
    inputArea.onContextRequested: tile.openMenu()
    function openMenu() { favoriteMenu.open() }
    ShellMenu {
        id: favoriteMenu
        property bool populated: false
        onAboutToShow: populated = true
        objectName: "favoriteMenu"
        Instantiator {
            id: desktopItems
            active: favoriteMenu.populated
            model: active ? tile.applications.desktopActions(tile.app.appId) : []
            delegate: ShellMenuItem {
                required property var modelData
                text: modelData.name
                onTriggered: {
                    if (tile.applications.launchAction(tile.app.appId, modelData.key)) tile.launched()
                }
            }
            onObjectAdded: (index, item) => favoriteMenu.insertItem(index, item)
            onObjectRemoved: (index, item) => favoriteMenu.removeItem(item)
        }
        MenuSeparator {
            objectName: "desktopActionSeparator"
            verticalPadding: 4
            contentItem: Rectangle { implicitHeight: 1; color: Theme.border }
            visible: desktopItems.count > 0
            height: visible ? implicitHeight : 0
        }
        ShellMenuItem {
            objectName: "pinAction"
            text: tile.applications.pinnedIds.includes(tile.app.appId)
                ? qsTr("Unpin from taskbar") : qsTr("Pin to taskbar")
            onTriggered: tile.applications.togglePin(tile.app.appId)
        }
        ShellMenuItem {
            objectName: "favoriteAction"
            text: tile.app.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            onTriggered: tile.applications.toggleFavorite(tile.app.appId)
        }
    }
    Rectangle {
        visible: tile.running
        width: 6
        height: 6
        radius: 3
        color: tile.listMode ? Theme.accentText : Theme.textOnAccent
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
    }
    ShellToolTip { visible: !tile.dragPreview; modelKey: tile.app.appId }
}
