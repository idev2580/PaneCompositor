// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: launcherHeader
    objectName: "launcherHeader"
    required property var session
    required property int currentTab
    required property bool compact
    spacing: 16
    signal tabSelected(int tab)
    property string pendingAction: ""
    // Height the header has with a fully expanded clock. Captured from
    // live layout (not computed) so fonts and DPI are always exact.
    property real expandedHeight: 0
    onHeightChanged: if (headerClock.collapseProgress === 0) expandedHeight = height
    RowLayout {
        objectName: "launcherTools"
        Layout.fillWidth: true
        spacing: 12
        LauncherClock { id: headerClock; compact: launcherHeader.compact; browsing: launcherHeader.currentTab === 1 }
        Item { Layout.fillWidth: true }
        ColumnLayout {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            spacing: 8
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Image {
                    source: launcherHeader.session.userIcon
                    visible: source.toString().length > 0
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    fillMode: Image.PreserveAspectFit
                }
                Label {
                    visible: !launcherHeader.compact
                    text: launcherHeader.session.userName
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                    Layout.maximumWidth: 160
                }
            }
            PowerMenu {
                Layout.alignment: Qt.AlignRight
                session: launcherHeader.session
                onConfirmationRequested: function(action) { launcherHeader.pendingAction = action; confirmation.open() }
            }
        }
    }
    LauncherTabs {
        Layout.alignment: Qt.AlignHCenter
        currentTab: launcherHeader.currentTab
        onTabSelected: function(tab) { launcherHeader.tabSelected(tab) }
    }
    property Item confirmationHost: Item {
        parent: launcherHeader.Overlay.overlay
        implicitWidth: parent ? parent.width : 0
        implicitHeight: parent ? parent.height : 0
        Dialog {
            id: confirmation
            objectName: "sessionConfirmation"
            title: launcherHeader.pendingAction === "logout" ? qsTr("Log out of this session?")
                : launcherHeader.pendingAction === "reboot" ? qsTr("Restart this computer?")
                : qsTr("Power off this computer?")
            standardButtons: Dialog.Ok | Dialog.Cancel
            background: ShellSurface {}
            footer: DialogButtonBox {
                background: null
                delegate: ShellButton {}
            }
            modal: true
            anchors.centerIn: parent
            onAccepted: launcherHeader.session.request(launcherHeader.pendingAction)
        }
    }
}
