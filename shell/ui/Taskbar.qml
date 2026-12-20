pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Item {
    id: taskbar
    objectName: "taskbar"
    required property var applications
    required property var windows
    required property bool portrait
    // Menus open away from the screen edge the bar sits on.
    property bool positionTop: true
    // Below the icon for a top bar, above it for a bottom bar.
    function menuY(buttonHeight, menuHeight) { return positionTop ? buttonHeight : -menuHeight }
    signal windowsRequested(string appId)
    Button {
        objectName: "activeAppsButton"
        visible: taskbar.portrait
        anchors.verticalCenter: parent.verticalCenter
        // Compositor icon (assets/compositor-icon.svg), no text (D50).
        Accessible.name: qsTr("Active windows")
        onClicked: taskbar.windowsRequested("")
        contentItem: Item {
            implicitWidth: 24
            implicitHeight: 24
            Image {
                objectName: "activeAppsIcon"
                anchors.fill: parent
                source: "icons/compositor-icon.svg"
                sourceSize: Qt.size(24, 24)
                fillMode: Image.PreserveAspectFit
            }
        }
        // Window count, kept from the former "ActiveApps (N)" label, in the
        // corner like the taskbar's own count.
        Label {
            objectName: "activeAppsCount"
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 2
            text: taskbar.windows.windows.length
            font.pixelSize: 11
        }
    }
    ListView {
        anchors.fill: parent
        visible: !taskbar.portrait
        orientation: ListView.Horizontal
        clip: true
        spacing: 4
        model: taskbar.windows.groups
        ScrollBar.horizontal: ScrollBar { }
        delegate: Button {
            id: appButton
            objectName: "taskbarApp-" + modelData.appId
            required property var modelData
            readonly property var app: taskbar.applications.application(modelData.appId)
            readonly property bool singleWindow: modelData.windows.length === 1
            readonly property var singleTarget: appButton.singleWindow ? modelData.windows[0] : null
            width: 52
            height: ListView.view.height
            icon.name: app.iconName
            icon.source: app.iconSource
            icon.color: "transparent"
            icon.width: 28
            icon.height: 28
            highlighted: modelData.active
            Accessible.name: app.name
            ToolTip.visible: hovered
            ToolTip.text: app.name + " · " + modelData.windows.length
            // In landscape, pick among several windows from a menu at the icon;
            // the centered window list is the portrait ActiveApps view.
            onClicked: {
                if (modelData.windows.length === 1) taskbar.windows.activate(modelData.windows[0].id)
                else windowMenu.open()
            }
            TapHandler {
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onTapped: function(eventPoint, button) {
                    if (button === Qt.RightButton) iconMenu.open()
                }
            }
            Menu {
                id: windowMenu
                objectName: "taskbarWindowMenu"
                popupType: Popup.Window
                x: 0
                y: taskbar.menuY(appButton.height, height)
                margins: -1
                Instantiator {
                    model: appButton.singleWindow ? [] : appButton.modelData.windows
                    delegate: MenuItem {
                        required property var modelData
                        objectName: "windowMenuItem-" + modelData.id
                        text: modelData.title || appButton.app.name
                        onTriggered: taskbar.windows.activate(modelData.id)
                    }
                    onObjectAdded: function(index, object) { windowMenu.insertItem(index, object) }
                    onObjectRemoved: function(index, object) { windowMenu.removeItem(object) }
                }
            }
            Menu {
                id: iconMenu
                objectName: "taskbarIconMenu"
                // Window-backed so the menu shows outside the 44px bar instead of clipping inside it.
                popupType: Popup.Window
                x: 0
                y: taskbar.menuY(appButton.height, height)
                margins: -1
                MenuItem {
                    objectName: "menuMinimize"
                    visible: appButton.singleWindow
                    text: qsTr("Minimize")
                    onTriggered: taskbar.windows.setMinimized(appButton.singleTarget.id, !appButton.singleTarget.minimized)
                }
                MenuItem {
                    objectName: "menuMaximize"
                    visible: appButton.singleWindow
                    text: qsTr("Maximize")
                    onTriggered: taskbar.windows.setMaximized(appButton.singleTarget.id, !appButton.singleTarget.maximized)
                }
                MenuItem {
                    objectName: "menuClose"
                    visible: appButton.singleWindow
                    text: qsTr("Close")
                    onTriggered: taskbar.windows.close(appButton.singleTarget.id)
                }
                MenuItem {
                    objectName: "menuCenter"
                    visible: appButton.singleWindow
                    text: qsTr("Goto Center")
                    onTriggered: taskbar.windows.centerWindow(appButton.singleTarget.id)
                }
                Instantiator {
                    model: appButton.singleWindow ? [] : appButton.modelData.windows
                    delegate: Menu {
                        required property var modelData
                        title: (modelData.title || "") + (modelData.title ? " · " : "") + (modelData.minimized ? qsTr("Minimized") : modelData.maximized ? qsTr("Maximized") : modelData.fullscreen ? qsTr("Fullscreen") : qsTr("None"))
                        objectName: "iconMenuSub-" + modelData.id
                        MenuItem {
                            objectName: "menuMinimize-" + modelData.id
                            text: qsTr("Minimize")
                            onTriggered: taskbar.windows.setMinimized(modelData.id, !modelData.minimized)
                        }
                        MenuItem {
                            objectName: "menuMaximize-" + modelData.id
                            text: qsTr("Maximize")
                            onTriggered: taskbar.windows.setMaximized(modelData.id, !modelData.maximized)
                        }
                        MenuItem {
                            objectName: "menuClose-" + modelData.id
                            text: qsTr("Close")
                            onTriggered: taskbar.windows.close(modelData.id)
                        }
                        MenuItem {
                            objectName: "menuCenter-" + modelData.id
                            text: qsTr("Goto Center")
                            onTriggered: taskbar.windows.centerWindow(modelData.id)
                        }
                    }
                    onObjectAdded: function(index, object) { iconMenu.addMenu(object) }
                    onObjectRemoved: function(index, object) { iconMenu.removeMenu(object) }
                }
            }
            Label {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                text: appButton.modelData.windows.length > 1 ? appButton.modelData.windows.length : ""
                font.pixelSize: 11
            }
        }
    }
}
