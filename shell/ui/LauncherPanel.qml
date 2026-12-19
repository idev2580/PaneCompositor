pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    title: qsTr("Applications")
    required property var applications
    required property var windows
    required property var session
    width: Screen.width
    height: Screen.height
    color: "transparent"
    property int currentTab: 0
    property bool requestedOpen: false
    property bool barOnTop: true
    function open() { requestedOpen = true; show() }
    function dismiss() { requestedOpen = false }
    function toggle() { if (requestedOpen) dismiss(); else open() }
    readonly property bool portrait: height > width
    onVisibleChanged: {
        if (!visible) { requestedOpen = false; reveal.reset() }
        else if (currentTab === 1) allApps.focusSearch()
    }
    LauncherReveal {
        id: reveal
        anchors.fill: parent
        shown: panel.visible && panel.requestedOpen
        backgroundColor: panel.shellBackground
        fromBottom: !panel.barOnTop
        onClosed: { if (!panel.requestedOpen) panel.hide() }
        DismissArea {
            objectName: "launcherBackground"
            anchors.fill: parent
            onDismissed: panel.dismiss()
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Math.min(32, panel.width * 0.04)
            spacing: 20
            LauncherHeader {
                id: header
                Layout.fillWidth: true
                session: panel.session
                currentTab: panel.currentTab
                compact: panel.width < 700
                onTabSelected: function(tab) { panel.currentTab = tab; if (tab === 1) allApps.focusSearch() }
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: panel.applications.error || panel.session.error
                color: Theme.error
                wrapMode: Text.Wrap
            }
            StackLayout {
                id: stack
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: panel.currentTab
                FavoritesView {
                    applications: panel.applications
                    windows: panel.windows
                    portrait: panel.portrait
                    referenceHeight: header.expandedHeight > 0 ? stack.height - (header.expandedHeight - header.height) : stack.height
                    onLaunched: panel.dismiss()
                    onBackgroundClicked: panel.dismiss()
                    onBrowseRequested: { panel.currentTab = 1; allApps.focusSearch() }
                }
                AllAppsView {
                    id: allApps
                    applications: panel.applications
                    windows: panel.windows
                    onLaunched: panel.dismiss()
                    onBackgroundClicked: panel.dismiss()
                }
            }
        }
    }
}
