// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: taskbar
    objectName: "taskbar"
    required property var applications
    required property var windows
    required property bool portrait
    // Hide the Activity button's text label when a narrow portrait bar needs
    // the horizontal room for the centred clock.
    property bool compact: false
    // Menus open away from the screen edge the bar sits on.
    property bool positionTop: true
    // Below the icon for a top bar, above it for a bottom bar.
    function menuY(buttonHeight, menuHeight) { return positionTop ? buttonHeight : -menuHeight }
    signal appClicked()
    readonly property var groups: taskGroups()
    // Keep the pressed delegate alive while focus and titles change. Rebuild
    // when membership changes so an old press cannot target a replacement.
    property var buttonGroups: []
    property var lastTarget: new Map()
    onGroupsChanged: {
        const next = new Map()
        for (const group of groups) {
            const previous = lastTarget.get(group.key)
            const ids = group.windows.map(w => w.id)
            const active = group.windows.find(w => w.active)?.id
            let pending = previous ? previous.pending.filter(id => ids.includes(id)) : []
            // A reply for an earlier click must not undo a later selection.
            // An unexpected active window instead starts a new cycle.
            if (active !== undefined && active !== previous?.active) {
                const reply = pending.indexOf(active)
                pending = reply < 0 ? [] : pending.slice(reply + 1)
            }
            const current = pending.length ? pending[pending.length - 1] : active ?? previous?.current
            if (ids.includes(current))
                next.set(group.key, {active, current, pending})
        }
        lastTarget = next
        if (groups.length !== buttonGroups.length || groups.some((group, i) => {
            const old = buttonGroups[i]
            return old.key !== group.key || old.windows.length !== group.windows.length
                || group.windows.some((w, j) => w.id !== old.windows[j].id)
        }))
            buttonGroups = groups
    }
    function activateGroup(group) {
        appClicked()
        if (!group.windows.length) {
            applications.launchId(group.appId)
            return
        }
        const members = group.windows.slice().sort((a, b) => a.id - b.id)
        const previous = lastTarget.get(group.key)
        const active = members.find(w => w.active)?.id
        const index = members.findIndex(w => w.id === (previous?.current ?? active))
        const target = members[(index + 1) % members.length]
        const pending = previous?.pending ?? []
        if (members.length > 1) pending.push(target.id)
        lastTarget.set(group.key, {active, current: target.id, pending})
        windows.activate(target.id)
    }
    function taskGroups() {
        const groups = windows.groups
        const pins = applications.pinnedIds
        if (!pins.length) return groups
        const remaining = groups.slice()
        const result = []
        for (const id of pins) {
            const members = []
            for (let i = remaining.length - 1; i >= 0; --i) {
                if (applications.application(remaining[i].appId).appId !== id) continue
                members.push(...remaining.splice(i, 1)[0].windows)
            }
            result.push({key: id, appId: id, windows: members, active: members.some(w => w.active)})
        }
        return result.concat(remaining)
    }
    signal windowsRequested(string appId)
    ShellButton {
        id: activityButton
        objectName: "activeAppsButton"
        visible: taskbar.portrait
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("Activity")
        Accessible.name: qsTr("Active windows")
        ShellToolTip { visible: taskbar.compact }
        onClicked: taskbar.windowsRequested("")
        contentItem: RowLayout {
            Image {
                objectName: "activeAppsIcon"
                source: "icons/compositor-icon.svg"
                sourceSize: Qt.size(24, 24)
                fillMode: Image.PreserveAspectFit
            }
            Label {
                objectName: "activeAppsLabel"
                visible: !taskbar.compact
                text: activityButton.text
                color: activityButton.palette.buttonText
            }
            Label {
                objectName: "activeAppsCount"
                text: taskbar.windows.windows.length
                color: activityButton.palette.buttonText
                font.pixelSize: 11
            }
        }
    }
    ListView {
        objectName: "taskbarApps"
        anchors.fill: parent
        visible: !taskbar.portrait
        orientation: ListView.Horizontal
        clip: true
        spacing: 4
        model: taskbar.buttonGroups
        // Even a faded scroll bar receives presses. Reserve its strip only
        // while the list overflows, keeping both hit areas disjoint.
        ScrollBar.horizontal: ScrollBar { id: scroll; visible: size < 1 }
        delegate: ShellButton {
            id: appButton
            objectName: "taskbarApp-" + group.appId
            required property int index
            required property var modelData
            readonly property var group: taskbar.groups[index] ?? modelData
            readonly property var app: taskbar.applications.application(group.appId)
            readonly property bool singleWindow: group.windows.length === 1
            readonly property var singleTarget: appButton.singleWindow ? group.windows[0] : null
            width: 52
            height: Math.max(0, ListView.view.height - (scroll.visible ? scroll.height : 0))
            icon.name: app.iconName
            icon.source: app.iconSource || "icons/compositor-icon.svg"
            icon.color: "transparent"
            icon.width: 28
            icon.height: 28
            highlighted: group.active
            Accessible.name: app.name
            ShellToolTip {
                text: appButton.app.name + " · " + appButton.group.windows.length
                modelKey: appButton.group.key
            }
            onClicked: taskbar.activateGroup(group)
            function openMenu() {
                taskbar.appClicked()
                if (!group.windows.length) pinMenu.open()
                else if (singleWindow) iconMenu.open()
                else groupMenu.open()
            }
            inputArea.onContextRequested: appButton.openMenu()
            ShellMenu {
                id: pinMenu
                objectName: "taskbarPinMenu"
                popupType: Popup.Window
                y: taskbar.menuY(taskbar.height, height)
                margins: -1
                ShellMenuItem {
                    text: qsTr("Unpin from taskbar")
                    onTriggered: taskbar.applications.togglePin(appButton.group.appId)
                }
            }
            ShellMenu {
                id: iconMenu
                objectName: "taskbarIconMenu"
                // Window-backed so the menu shows outside the 44px bar instead of clipping inside it.
                popupType: Popup.Window
                x: 0
                y: taskbar.menuY(taskbar.height, height)
                margins: -1
                ShellMenuItem {
                    objectName: "menuMinimize"
                    text: qsTr("Minimize")
                    onTriggered: taskbar.windows.setMinimized(appButton.singleTarget.id, !appButton.singleTarget.minimized)
                }
                ShellMenuItem {
                    objectName: "menuMaximize"
                    text: qsTr("Maximize")
                    onTriggered: taskbar.windows.setMaximized(appButton.singleTarget.id, !appButton.singleTarget.maximized)
                }
                ShellMenuItem {
                    objectName: "menuClose"
                    text: qsTr("Close")
                    onTriggered: taskbar.windows.close(appButton.singleTarget.id)
                }
                ShellMenuItem {
                    objectName: "menuCenter"
                    text: qsTr("Goto Center")
                    onTriggered: taskbar.windows.centerWindow(appButton.singleTarget.id)
                }
            }
            ShellMenu {
                id: groupMenu
                objectName: "taskbarGroupMenu"
                popupType: Popup.Window
                x: 0
                y: taskbar.menuY(taskbar.height, height)
                margins: -1
                Instantiator {
                    model: appButton.singleWindow ? [] : appButton.group.windows
                    delegate: ShellMenu {
                        required property var modelData
                        title: (modelData.title || "") + (modelData.title ? " · " : "") + (modelData.minimized ? qsTr("Minimized") : modelData.maximized ? qsTr("Maximized") : modelData.fullscreen ? qsTr("Fullscreen") : qsTr("None"))
                        objectName: "iconMenuSub-" + modelData.id
                        ShellMenuItem {
                            objectName: "menuMinimize-" + modelData.id
                            text: qsTr("Minimize")
                            onTriggered: taskbar.windows.setMinimized(modelData.id, !modelData.minimized)
                        }
                        ShellMenuItem {
                            objectName: "menuMaximize-" + modelData.id
                            text: qsTr("Maximize")
                            onTriggered: taskbar.windows.setMaximized(modelData.id, !modelData.maximized)
                        }
                        ShellMenuItem {
                            objectName: "menuClose-" + modelData.id
                            text: qsTr("Close")
                            onTriggered: taskbar.windows.close(modelData.id)
                        }
                        ShellMenuItem {
                            objectName: "menuCenter-" + modelData.id
                            text: qsTr("Goto Center")
                            onTriggered: taskbar.windows.centerWindow(modelData.id)
                        }
                    }
                    onObjectAdded: function(index, object) { groupMenu.addMenu(object) }
                    onObjectRemoved: function(index, object) { groupMenu.removeMenu(object) }
                }
            }
            Label {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                text: appButton.group.windows.length > 1 ? appButton.group.windows.length : ""
                font.pixelSize: 11
                color: appButton.highlighted ? Theme.textOnAccent : Theme.text
            }
        }
    }
}
