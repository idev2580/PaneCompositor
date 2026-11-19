pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Item {
    id: taskbar
    objectName: "taskbar"
    required property var applications
    required property var windows
    required property bool portrait
    signal windowsRequested(string appId)
    signal iconMenuRequested(string appId, real clickX, real barWidth)
    Button {
        objectName: "activeAppsButton"
        visible: taskbar.portrait
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("ActiveApps (%1)").arg(taskbar.windows.windows.length)
        onClicked: taskbar.windowsRequested("")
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
            onClicked: {
                if (modelData.windows.length === 1) taskbar.windows.activate(modelData.windows[0].id)
                else taskbar.windowsRequested(modelData.appId)
            }
            TapHandler {
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onTapped: function(eventPoint, button) {
                    if (button === Qt.RightButton) {
                        const window = appButton.Window.window
                        const barWidth = window ? window.width : 1000
                        taskbar.iconMenuRequested(appButton.modelData.appId, eventPoint.scenePosition.x, barWidth)
                    }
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
