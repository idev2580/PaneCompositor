// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

Button {
    id: tile
    required property var app
    required property var applications
    required property var windows
    property bool listMode: false
    property bool held: false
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
    background: Rectangle {
        // Grid tiles are drawn in the main colour, list rows as raised areas.
        // A grid tile with keyboard focus stays in the main colour: on the
        // darker hover and press shades the focus ring would not show.
        color: tile.listMode ? (tile.down ? Theme.surfacePressed : tile.hovered ? Theme.surfaceHover : Theme.surface)
            : (tile.visualFocus ? Theme.accent : tile.down ? Theme.accentPressed : tile.hovered ? Theme.accentHover : Theme.accent)
        border.color: tile.visualFocus ? Theme.focusRing : Theme.tileBorder
        border.width: tile.visualFocus ? 2 : 1
        radius: 2
    }
    onPressedChanged: { if (pressed) held = false }
    onClicked: { if (!held && applications.launchId(app.appId)) launched() }
    TapHandler {
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onLongPressed: { tile.held = true; if (!tile.reorderable) favoriteMenu.open() }
        onTapped: function(eventPoint, button) { if (button === Qt.RightButton) favoriteMenu.open() }
    }
    function openMenu() { favoriteMenu.open() }
    Menu {
        id: favoriteMenu
        property bool populated: false
        onAboutToShow: populated = true
        objectName: "favoriteMenu"
        Instantiator {
            active: favoriteMenu.populated
            model: active ? tile.applications.desktopActions(tile.app.appId) : []
            delegate: MenuItem {
                required property var modelData
                text: modelData.name
                onTriggered: {
                    if (tile.applications.launchAction(tile.app.appId, modelData.key)) tile.launched()
                }
            }
            onObjectAdded: (index, item) => favoriteMenu.insertItem(index, item)
            onObjectRemoved: (index, item) => favoriteMenu.removeItem(item)
        }
        MenuItem {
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
    ToolTip.visible: hovered
    ToolTip.text: app.name
}
