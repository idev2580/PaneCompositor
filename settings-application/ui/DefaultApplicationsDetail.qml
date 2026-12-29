// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: root
    required property var service
    property bool showBack: false
    signal backClicked
    title: qsTr("Default Applications")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    readonly property var groups: [
        { label: qsTr("Web browser"), detail: "HTTP, HTTPS, HTML",
          types: ["x-scheme-handler/http", "x-scheme-handler/https", "text/html"] },
        { label: qsTr("Email"), types: ["x-scheme-handler/mailto"] },
        { label: qsTr("File manager"), types: ["inode/directory"] },
        { label: qsTr("Text editor"), types: ["text/plain"] },
        { label: qsTr("PDF viewer"), types: ["application/pdf"] },
        { label: qsTr("Image viewer"), detail: "PNG, JPEG, GIF, WebP",
          types: ["image/png", "image/jpeg", "image/gif", "image/webp"] },
        { label: qsTr("Music player"), detail: "MP3, FLAC", types: ["audio/mpeg", "audio/flac"] },
        { label: qsTr("Video player"), detail: "MP4, WebM", types: ["video/mp4", "video/webm"] }
    ]
    property var apps: []
    property var defaults: ({})
    property var allTypes: []
    property string selectedType: ""
    property string error: ""
    property bool busy: false
    property var requested: []
    property string saving: ""

    function reload() {
        busy = true
        error = ""
        saving = ""
        service.callLater("catalog", "GetApplications", [])
    }
    function query(types) {
        requested = types
        error = ""
        busy = true
        service.callLater("query", "GetDefaults", [types])
    }
    function save(types, id) {
        error = ""
        busy = true
        saving = id
        requested = types
        service.callLater("save", "SetDefault", [types, id])
    }
    Component.onCompleted: reload()
    Connections {
        target: root.service
        function onRestarted() { root.reload() }
        function onReplied(tag, value, message) {
            if (message || !value) {
                root.error = message || qsTr("Cannot read default applications.")
            } else if (tag === "catalog") {
                const types = new Set()
                root.apps = Object.keys(value).map(id => {
                    const app = value[id]
                    for (const type of app.types) types.add(type)
                    return { id, name: app.name, types: Array.from(app.types) }
                }).sort((a, b) => a.name.localeCompare(b.name))
                root.allTypes = Array.from(types).sort()
                root.selectedType = ""
                let initial = []
                for (const group of root.groups) initial = initial.concat(group.types)
                root.query(initial)
                return
            } else {
                const result = tag === "save" ? (value.defaults || {}) : value
                root.defaults = Object.assign({}, root.defaults, result)
                if (tag === "save" && (!value.saved || root.requested.some(t => result[t] !== root.saving)))
                    root.error = qsTr("Some defaults could not be changed. Check the file types below.")
                else if (root.requested.some(t => result[t] === undefined))
                    root.error = qsTr("Could not read all defaults. Check that xdg-mime is installed.")
            }
            root.busy = false
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Changes apply to your user account across desktops.")
                color: Theme.textSecondary
            }
            BusyIndicator { visible: root.busy; running: visible; implicitWidth: 26; implicitHeight: 26 }
            ShellButton {
                objectName: "refreshApplications"
                text: qsTr("Refresh")
                enabled: !root.busy
                onClicked: root.reload()
            }
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: root.error !== ""
            type: Kirigami.MessageType.Error
            text: root.error
        }
        Repeater {
            model: root.groups
            delegate: ApplicationPicker {
                required property var modelData
                Layout.fillWidth: true
                page: root
                label: modelData.label
                description: modelData.detail || ""
                types: modelData.types
            }
        }
        Kirigami.Separator { Layout.fillWidth: true }
        Kirigami.Heading { level: 3; text: qsTr("File types and protocols") }
        TextField {
            background: ShellFieldBackground {}
            id: filter
            Layout.fillWidth: true
            placeholderText: qsTr("Filter by type, e.g. png or mailto")
            onTextChanged: root.selectedType = ""
        }
        ShellComboBox {
            objectName: "mimeTypePicker"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            enabled: !root.busy && count > 0
            model: root.allTypes.filter(type => type.includes(filter.text.trim().toLowerCase()))
            currentIndex: model.indexOf(root.selectedType)
            displayText: root.selectedType || (count ? qsTr("Choose a type") : qsTr("No matching types"))
            onActivated: index => {
                root.selectedType = model[index]
                root.query([root.selectedType])
            }
        }
        ApplicationPicker {
            Layout.fillWidth: true
            visible: root.selectedType !== ""
            singleType: true
            page: root
            label: qsTr("Open with")
            types: [root.selectedType]
        }
    }
}
