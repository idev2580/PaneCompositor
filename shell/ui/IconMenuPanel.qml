pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Right-click menu as its own layer-shell panel: a 44px bar window cannot
// show an overflowing Menu, so the actions live here, below the bar.
// Single window: actions directly. Group: window list first, then actions.
PanelWindow {
    id: menu
    title: qsTr("Window actions")
    color: shellBackground
    required property var applications
    required property var windows
    property string appId: ""
    property var selectedWindow: null
    readonly property var entries: windows.windows.filter(function(window) {
        return menu.appId === "" || window.appId.toLowerCase().replace(/\.desktop$/, "") === menu.appId.toLowerCase().replace(/\.desktop$/, "")
    })
    readonly property var target: menu.selectedWindow !== null ? menu.selectedWindow : (menu.entries.length === 1 ? menu.entries[0] : null)
    readonly property var targetApp: menu.target !== null ? menu.applications.application(menu.target.appId) : null
    readonly property string targetTitle: menu.target === null ? "" : (menu.target.title || (menu.targetApp !== null ? menu.targetApp.name : ""))
    function windowState(window) {
        if (window.minimized) return qsTr("Minimized")
        if (window.maximized) return qsTr("Maximized")
        if (window.fullscreen) return qsTr("Fullscreen")
        return qsTr("None")
    }
    function act(fn) { fn(); menu.hide() }
    width: 240
    height: 320
    onAppIdChanged: menu.selectedWindow = null
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Window actions"); font.bold: true; Layout.fillWidth: true }
            Button { objectName: "iconMenuClose"; text: qsTr("Close"); onClicked: menu.hide() }
        }
        ScrollView {
            id: menuScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical: ScrollBar { }
            ColumnLayout {
                width: menuScroll.availableWidth
                spacing: 4
                Repeater {
                    objectName: "iconMenuRepeater"
                    model: menu.target === null ? menu.entries : []
                    delegate: Button {
                        required property var modelData
                        required property int index
                        objectName: "iconMenuEntry-" + modelData.id
                        Layout.fillWidth: true
                        text: (modelData.title || "") + (modelData.title ? " · " : "") + menu.windowState(modelData)
                        onClicked: menu.selectedWindow = modelData
                    }
                }
                RowLayout {
                    visible: menu.target !== null
                    Layout.fillWidth: true
                    spacing: 8
                    ToolButton {
                        icon.name: menu.targetApp ? menu.targetApp.iconName : ""
                        icon.source: menu.targetApp && menu.targetApp.iconSource ? menu.targetApp.iconSource : ""
                        icon.color: "transparent"
                        display: AbstractButton.IconOnly
                        icon.width: 24
                        icon.height: 24
                        flat: true
                        enabled: false
                        palette.disabled.buttonText: "#ffffff"
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        Accessible.ignored: true
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: menu.targetTitle; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { objectName: "iconMenuState"; text: menu.target === null ? "" : menu.windowState(menu.target); font.pixelSize: 12; color: "#bed6e7" }
                    }
                }
                ColumnLayout {
                    objectName: "iconMenuActions"
                    visible: menu.target !== null
                    Layout.fillWidth: true
                    spacing: 4
                    Button { objectName: "menuMinimize"; text: qsTr("Minimize"); Layout.fillWidth: true; onClicked: menu.act(function() { menu.windows.setMinimized(menu.target.id, !menu.target.minimized) }) }
                    Button { objectName: "menuMaximize"; text: qsTr("Maximize"); Layout.fillWidth: true; onClicked: menu.act(function() { menu.windows.setMaximized(menu.target.id, !menu.target.maximized) }) }
                    Button { objectName: "menuClose"; text: qsTr("Close"); Layout.fillWidth: true; onClicked: menu.act(function() { menu.windows.close(menu.target.id) }) }
                    Button { objectName: "menuCenter"; text: qsTr("Goto Center"); Layout.fillWidth: true; onClicked: menu.act(function() { menu.windows.centerWindow(menu.target.id) }) }
                    Button { objectName: "menuBack"; text: qsTr("Back"); visible: menu.entries.length > 1; Layout.fillWidth: true; onClicked: menu.selectedWindow = null }
                }
                Label {
                    visible: menu.entries.length === 0
                    text: qsTr("No open windows")
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
