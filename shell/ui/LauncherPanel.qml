pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelWindow {
    id: panel
    title: qsTr("Applications")
    required property var applications
    onVisibleChanged: {
        if (visible) search.forceActiveFocus()
    }
    onActiveChanged: {
        if (active) search.forceActiveFocus()
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Applications"); font.bold: true; Layout.fillWidth: true }
            Button { text: qsTr("Close"); onClicked: panel.hide() }
        }
        TextField {
            id: search
            objectName: "launcherSearch"
            Layout.fillWidth: true
            placeholderText: qsTr("Search applications")
            onTextChanged: panel.applications.query = text
            onAccepted: {
                if (applicationsList.count > 0 && panel.applications.launch(0)) panel.hide()
            }
        }
        Label {
            visible: text.length > 0
            text: panel.applications.error
            color: "#ffaaaa"
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        ListView {
            id: applicationsList
            objectName: "applicationsList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.applications
            spacing: 4
            ScrollBar.vertical: ScrollBar { }
            delegate: Button {
                objectName: "applicationButton"
                required property string name
                required property string iconName
                required property string iconSource
                required property int index
                width: ListView.view.width
                text: name
                icon.name: iconName
                icon.source: iconSource
                icon.color: "transparent"
                icon.width: 24
                icon.height: 24
                onClicked: {
                    if (panel.applications.launch(index)) panel.hide()
                }
            }
            Label {
                anchors.centerIn: parent
                visible: applicationsList.count === 0
                text: qsTr("No applications found")
            }
        }
    }
}
