import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Shortcut keys of the compositor's actions (docs/design/Shortcuts.md).
// Every action shows its keys; a key is added by pressing it while the
// compositor captures, removed with the delete button next to it, and the
// reset button restores the defaults. A key used by another action can be
// moved here after confirmation. Every button carries an icon.
Kirigami.ScrollablePage {
    id: root

    required property var shortcutClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    // Action the running capture adds a key to.
    property string captureTarget: ""
    // Pending move: the key and the action that owns it now.
    property string moveKey: ""
    property string moveFrom: ""
    property string message: ""

    signal backClicked

    title: qsTr("Shortcuts")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    // "Ctrl+Alt+Super+l" -> "Ctrl+Alt+Win+L".
    function displayKey(key) {
        const names = {
            "Super": qsTr("Win"),
            "Escape": qsTr("Esc"),
            "Print": qsTr("Print Screen"),
            "Left": "←",
            "Right": "→",
            "Up": "↑",
            "Down": "↓",
            "Return": qsTr("Enter"),
            "Delete": qsTr("Del"),
            "space": qsTr("Space")
        }
        return key.split("+").map(function (part) {
            if (names[part] !== undefined)
                return names[part]
            if (part.length === 1)
                return part.toUpperCase()
            return part
        }).join("+")
    }

    function actionById(id) {
        const list = root.shortcutClient.shortcuts
        for (let i = 0; i < list.length; i++) {
            if (list[i].id === id)
                return list[i]
        }
        return null
    }

    function ownerOf(key) {
        const list = root.shortcutClient.shortcuts
        for (let i = 0; i < list.length; i++) {
            if (list[i].keys.indexOf(key) >= 0)
                return list[i]
        }
        return null
    }

    // Ctrl+Alt+F1..F12 switch virtual terminals and cannot be used.
    function reserved(key) {
        return /^Ctrl\+Alt\+F([1-9]|1[0-2])$/.test(key)
    }

    function sameKeys(a, b) {
        return a.length === b.length && a.every(function (key, index) {
            return key === b[index]
        })
    }

    function startCapture(id) {
        root.message = ""
        root.captureTarget = id
        if (!root.shortcutClient.startCapture()) {
            root.captureTarget = ""
            root.message = qsTr("Could not start reading keys.")
        }
    }

    function addKey(id, key) {
        const action = actionById(id)
        if (!action || action.keys.indexOf(key) >= 0)
            return
        const owner = ownerOf(key)
        if (owner) {
            root.moveKey = key
            root.moveFrom = owner.id
            moveDialog.open()
            return
        }
        const changes = {}
        changes[id] = action.keys.concat([key])
        if (!root.shortcutClient.setShortcuts(changes))
            root.message = qsTr("The key could not be set.")
    }

    function confirmMove() {
        const target = actionById(root.captureTarget)
        const owner = actionById(root.moveFrom)
        if (target && owner) {
            const changes = {}
            changes[owner.id] = owner.keys.filter(function (key) {
                return key !== root.moveKey
            })
            changes[target.id] = target.keys.concat([root.moveKey])
            if (!root.shortcutClient.setShortcuts(changes))
                root.message = qsTr("The key could not be moved.")
        }
        root.moveKey = ""
        root.moveFrom = ""
    }

    function removeKey(id, key) {
        const action = actionById(id)
        if (!action)
            return
        const changes = {}
        changes[id] = action.keys.filter(function (existing) {
            return existing !== key
        })
        root.shortcutClient.setShortcuts(changes)
    }

    Connections {
        target: root.shortcutClient

        function onCaptured(key) {
            if (key === "") {
                root.captureTarget = ""
                return
            }
            if (root.reserved(key)) {
                root.message = qsTr("%1 is reserved for switching virtual consoles.")
                    .arg(root.displayKey(key))
                return
            }
            root.addKey(root.captureTarget, key)
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Kirigami.InlineMessage {
            objectName: "shortcutMessage"
            Layout.fillWidth: true
            type: Kirigami.MessageType.Warning
            visible: root.message !== ""
            text: root.message
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.shortcutClient.available
            text: qsTr("Settings daemon or compositor unavailable.")
        }

        Repeater {
            model: root.shortcutClient.shortcuts

            delegate: ColumnLayout {
                id: row

                required property var modelData

                objectName: "shortcutRow-" + modelData.id
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.fillWidth: true

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.bold: true
                        text: row.modelData.label
                    }
                    ToolButton {
                        objectName: "addKey-" + row.modelData.id
                        icon.name: "list-add"
                        display: AbstractButton.IconOnly
                        text: qsTr("Add key")
                        enabled: root.shortcutClient.available && !root.shortcutClient.capturing
                        onClicked: root.startCapture(row.modelData.id)
                        ToolTip.visible: hovered
                        ToolTip.text: text
                    }
                    ToolButton {
                        objectName: "resetKeys-" + row.modelData.id
                        icon.name: "edit-undo"
                        display: AbstractButton.IconOnly
                        text: qsTr("Reset to default")
                        enabled: root.shortcutClient.available && !root.shortcutClient.capturing
                                 && !root.sameKeys(row.modelData.keys, row.modelData.default_keys)
                        onClicked: root.shortcutClient.resetShortcut(row.modelData.id)
                        ToolTip.visible: hovered
                        ToolTip.text: text
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Repeater {
                        model: row.modelData.keys

                        delegate: Kirigami.Chip {
                            required property string modelData

                            objectName: "keyChip-" + row.modelData.id + "-" + modelData
                            text: root.displayKey(modelData)
                            checkable: false
                            closable: true
                            enabled: !root.shortcutClient.capturing
                            onRemoved: root.removeKey(row.modelData.id, modelData)
                        }
                    }

                    Label {
                        visible: row.modelData.keys.length === 0
                        font.italic: true
                        text: qsTr("No key")
                    }

                    // Shown in place of a new key while the compositor reads one.
                    RowLayout {
                        visible: root.shortcutClient.capturing && root.captureTarget === row.modelData.id

                        BusyIndicator {
                            implicitWidth: Kirigami.Units.iconSizes.medium
                            implicitHeight: Kirigami.Units.iconSizes.medium
                            running: parent.visible
                        }
                        Label {
                            text: qsTr("Press the new key combination…")
                        }
                        ToolButton {
                            objectName: "cancelCapture"
                            icon.name: "dialog-cancel"
                            display: AbstractButton.IconOnly
                            text: qsTr("Cancel")
                            onClicked: root.shortcutClient.cancelCapture()
                            ToolTip.visible: hovered
                            ToolTip.text: text
                        }
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                }
            }
        }
    }

    Kirigami.PromptDialog {
        id: moveDialog

        objectName: "moveKeyDialog"
        title: qsTr("Key already in use")
        subtitle: {
            const owner = root.actionById(root.moveFrom)
            const target = root.actionById(root.captureTarget)
            return qsTr("%1 is used by \"%2\". Move it to \"%3\"?")
                .arg(root.displayKey(root.moveKey))
                .arg(owner ? owner.label : "")
                .arg(target ? target.label : "")
        }
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: qsTr("Move")
                icon.name: "dialog-ok-apply"
                onTriggered: {
                    root.confirmMove()
                    moveDialog.close()
                }
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                onTriggered: {
                    root.moveKey = ""
                    root.moveFrom = ""
                    moveDialog.close()
                }
            }
        ]
    }
}
