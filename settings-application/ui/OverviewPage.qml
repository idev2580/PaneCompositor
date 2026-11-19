import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Wide: sidebar + detail side by side with a draggable splitter.
// Narrow: list or full-screen detail. Paints an opaque background.
Pane {
    id: root

    required property var displayClient
    required property var inputClient
    required property var shellClient
    required property bool isNarrow
    required property string currentCategory
    required property bool detailOpen

    signal categorySelected(string id)
    signal backRequested

    padding: 0

    function detailTitle(id) {
        if (id === "display")
            return qsTr("Display Settings")
        if (id === "inputs")
            return qsTr("Inputs")
        if (id === "shell")
            return qsTr("Shell")
        return ""
    }

    Component {
        id: displayPage

        DisplayDetail {
            displayClient: root.displayClient
        }
    }

    Component {
        id: inputsPage

        InputsDetail {
            inputClient: root.inputClient
        }
    }

    Component {
        id: shellPage

        ShellDetail {
            shellClient: root.shellClient
        }
    }

    Component {
        id: emptyPage

        Label {
            objectName: "detailPlaceholder"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
            text: qsTr("Select a category from the list")
        }
    }

    SplitView {
        id: wideRow

        objectName: "wideRow"
        anchors.fill: parent
        anchors.margins: 16
        visible: !root.isNarrow
        orientation: Qt.Horizontal

        SettingsSidebar {
            objectName: "sidebarWide"
            SplitView.preferredWidth: 220
            SplitView.minimumWidth: 160
            SplitView.maximumWidth: 320
            currentCategory: root.currentCategory
            onSelected: function (id) { root.categorySelected(id) }
        }
        Loader {
            SplitView.fillWidth: true
            sourceComponent: root.currentCategory === "display" ? displayPage : root.currentCategory === "inputs" ? inputsPage : root.currentCategory === "shell" ? shellPage : emptyPage
        }
    }

    SettingsSidebar {
        id: narrowList

        objectName: "narrowList"
        anchors.fill: parent
        anchors.margins: 16
        visible: root.isNarrow && !root.detailOpen
        currentCategory: root.currentCategory
        onSelected: function (id) { root.categorySelected(id) }
    }

    ColumnLayout {
        id: narrowDetail

        objectName: "narrowDetail"
        anchors.fill: parent
        spacing: 0
        visible: root.isNarrow && root.detailOpen

        ToolBar {
            Layout.fillWidth: true

            RowLayout {
                anchors.fill: parent
                spacing: 8

                ToolButton {
                    objectName: "backButton"
                    text: qsTr("‹ Back")
                    onClicked: root.backRequested()
                }
                Label {
                    Layout.fillWidth: true
                    font.bold: true
                    text: root.detailTitle(root.currentCategory)
                }
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            active: root.currentCategory === "display" || root.currentCategory === "inputs" || root.currentCategory === "shell"
            sourceComponent: root.currentCategory === "inputs" ? inputsPage : root.currentCategory === "shell" ? shellPage : displayPage
        }
    }
}
