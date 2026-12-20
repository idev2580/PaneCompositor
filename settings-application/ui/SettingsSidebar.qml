import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

// Category list (column 0 of the page row). Each entry selects the
// settings page shown in column 1. A new section adds an entry to
// `sections` and a matching page in Main.qml.
Kirigami.ScrollablePage {
    id: root

    property string currentCategory: ""
    readonly property var sections: [
        { "id": "display", "title": qsTr("Display Settings") },
        { "id": "inputs", "title": qsTr("Inputs") },
        { "id": "network", "title": qsTr("Network") },
        { "id": "bluetooth", "title": qsTr("Bluetooth") },
        { "id": "sound", "title": qsTr("Sound") },
        { "id": "brightness", "title": qsTr("Brightness") },
        { "id": "shell", "title": qsTr("Shell") },
        { "id": "shortcuts", "title": qsTr("Shortcuts") },
        { "id": "power", "title": qsTr("Power") },
        { "id": "lock", "title": qsTr("Lock Screen") }
    ]

    signal selected(string id)

    title: qsTr("Settings")

    // Wide mode: the list column is resizable by dragging its separator.
    Kirigami.ColumnView.interactiveResizeEnabled: true
    Kirigami.ColumnView.preferredWidth: 220
    Kirigami.ColumnView.minimumWidth: 160
    Kirigami.ColumnView.maximumWidth: 320
    Kirigami.ColumnView.fillWidth: false

    ListView {
        model: root.sections

        delegate: ItemDelegate {
            required property var modelData

            objectName: "categoryRow-" + modelData.id
            width: ListView.view.width
            text: modelData.title
            highlighted: root.currentCategory === modelData.id
            onClicked: root.selected(modelData.id)
        }
    }
}
