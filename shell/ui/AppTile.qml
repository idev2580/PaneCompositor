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
    palette.buttonText: "#ffffff"
    background: Rectangle {
        color: tile.down ? "#245575" : tile.hovered ? "#357fa6" : tile.listMode ? "#183d58" : "#236586"
        border.color: tile.visualFocus ? "#ffffff" : "#408bc2df"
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
    Menu {
        id: favoriteMenu
        objectName: "favoriteMenu"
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
        color: "#87d7ff"
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
    }
    ToolTip.visible: hovered
    ToolTip.text: app.name
}
