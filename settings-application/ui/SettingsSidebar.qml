import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Left-hand section list for the Settings app. Each entry selects the
// settings section shown on the right. A new section adds an entry to
// `sections` and a matching right-hand page.
ColumnLayout {
    id: root

    property string currentCategory: ""
    readonly property var sections: [
        { "id": "display", "title": qsTr("Display Settings") },
        { "id": "inputs", "title": qsTr("Inputs") },
        { "id": "shell", "title": qsTr("Shell") }
    ]

    signal selected(string id)

    spacing: 4

    Repeater {
        model: root.sections

        delegate: Button {
            required property var modelData
            required property int index

            objectName: "categoryRow-" + modelData.id
            Layout.fillWidth: true
            text: modelData.title
            flat: true
            highlighted: root.currentCategory === modelData.id
            onClicked: root.selected(modelData.id)
        }
    }

    Item {
        Layout.fillHeight: true
    }
}
