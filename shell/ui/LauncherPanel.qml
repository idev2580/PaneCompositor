// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    property int transparency: 12
    title: qsTr("Applications")
    required property var applications
    required property var windows
    required property var session
    width: Screen.width
    color: "transparent"
    property int currentTab: 0
    property QtObject revealTimeout
    property bool requestedOpen: false
    property bool barOnTop: true
    function open() { requestedOpen = true; show() }
    function dismiss() { requestedOpen = false }
    function toggle() { if (requestedOpen) dismiss(); else open() }
    readonly property bool portrait: height > width
    // Exit zone (docs/design/LauncherExitZone.md): a strip on the edge away
    // from the bar. Only this strip closes the launcher by a tap; blank
    // spots on the sheet do not.
    readonly property int exitZoneExtent: portrait ? 96 : 80
    onVisibleChanged: {
        if (!visible) { requestedOpen = false; reveal.reset() }
        else if (currentTab === 1) allApps.focusSearch()
    }
    LauncherReveal {
        id: reveal
        timeout: panel.revealTimeout
        anchors.fill: parent
        shown: panel.visible && panel.requestedOpen
        fromBottom: !panel.barOnTop
        onClosed: { if (!panel.requestedOpen) panel.hide() }
        LauncherExitZone {
            sheetAbove: panel.barOnTop
            y: panel.barOnTop ? panel.height - height : 0
            width: panel.width
            height: panel.exitZoneExtent
            onDismissed: panel.dismiss()
        }
        // The sheet and the exit strip share a straight edge.
        Rectangle {
            id: sheet
            objectName: "launcherSheet"
            y: panel.barOnTop ? 0 : panel.exitZoneExtent
            width: panel.width
            height: panel.height - panel.exitZoneExtent
            color: Qt.alpha(Theme.background, 1 - panel.transparency / 100)
            readonly property real inset: Math.min(32, panel.width * 0.04)
            HintSlot {
                id: slot
                objectName: "launcherHintSlot"
                panel: sheet
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: sheet.inset
                compact: sheet.height < 400
                blocked: !reveal.shown || reveal.animating
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: sheet.inset
                anchors.bottomMargin: sheet.inset + slot.height + 4
                clip: true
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
                    clip: true
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: panel.currentTab
                    FavoritesView {
                        applications: panel.applications
                        windows: panel.windows
                        portrait: panel.portrait
                        referenceHeight: header.expandedHeight > 0 ? stack.height - (header.expandedHeight - header.height) : stack.height
                        onLaunched: panel.dismiss()
                        onBrowseRequested: { panel.currentTab = 1; allApps.focusSearch() }
                    }
                    AllAppsView {
                        id: allApps
                        applications: panel.applications
                        windows: panel.windows
                        onLaunched: panel.dismiss()
                    }
                }
            }
        }
    }
}
