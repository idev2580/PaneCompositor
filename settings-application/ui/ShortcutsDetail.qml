// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Shortcut keys of the compositor's actions (docs/design/Shortcuts.md).
// Every action shows its keys; a key is added by pressing it while the
// compositor captures, removed with the delete button next to it, and the
// reset button restores the defaults. A key used by another action can be
// moved here after confirmation, and resetting takes a default key back
// from another action after confirmation. Every button carries an icon.
Kirigami.ScrollablePage {
    id: root

    required property var shortcutClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    // Action the running capture adds a key to.
    property string captureTarget: ""
    // Changes waiting for the user's confirmation in confirmDialog.
    property var pendingChanges: null
    property string confirmText: ""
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

    // A copy as a JS array: QStringList values from C++ are sequence
    // objects, which concat() does not spread.
    function keysOf(action) {
        return Array.from(action.keys)
    }

    function askConfirm(text, changes) {
        root.confirmText = text
        root.pendingChanges = changes
        confirmDialog.open()
    }

    function addKey(id, key) {
        const action = actionById(id)
        if (!action)
            return
        const keys = keysOf(action)
        if (keys.indexOf(key) >= 0) {
            root.message = qsTr("%1 is already set for \"%2\".")
                .arg(root.displayKey(key)).arg(action.label)
            return
        }
        const changes = {}
        changes[id] = keys.concat([key])
        const owner = ownerOf(key)
        if (owner) {
            changes[owner.id] = keysOf(owner).filter(function (existing) {
                return existing !== key
            })
            askConfirm(qsTr("%1 is used by \"%2\". Move it to \"%3\"?")
                           .arg(root.displayKey(key)).arg(owner.label).arg(action.label),
                       changes)
            return
        }
        if (!root.shortcutClient.setShortcuts(changes))
            root.message = qsTr("The key could not be set.")
    }

    // A default key that another action took stays there unless the user
    // moves it back.
    function resetKeys(id) {
        const action = actionById(id)
        if (!action)
            return
        const defaults = Array.from(action.default_keys)
        const changes = {}
        const taken = []
        const owners = []
        defaults.forEach(function (key) {
            const owner = ownerOf(key)
            if (!owner || owner.id === id)
                return
            const remaining = changes[owner.id] !== undefined ? changes[owner.id] : keysOf(owner)
            changes[owner.id] = remaining.filter(function (existing) {
                return existing !== key
            })
            taken.push(root.displayKey(key))
            if (owners.indexOf(owner.label) < 0)
                owners.push(owner.label)
        })
        if (taken.length === 0) {
            if (!root.shortcutClient.resetShortcut(id))
                root.message = qsTr("The keys could not be reset.")
            return
        }
        changes[id] = defaults
        askConfirm(qsTr("%1 is used by \"%2\". Move it back to \"%3\"?")
                       .arg(taken.join(", ")).arg(owners.join("\", \"")).arg(action.label),
                   changes)
    }

    function confirmPending() {
        if (root.pendingChanges && !root.shortcutClient.setShortcuts(root.pendingChanges))
            root.message = qsTr("The keys could not be changed.")
        root.pendingChanges = null
    }

    function removeKey(id, key) {
        const action = actionById(id)
        if (!action)
            return
        const changes = {}
        changes[id] = keysOf(action).filter(function (existing) {
            return existing !== key
        })
        if (!root.shortcutClient.setShortcuts(changes))
            root.message = qsTr("The key could not be removed.")
    }

    // Leaving the page must not leave the compositor reading keys.
    Component.onDestruction: {
        if (root.shortcutClient.capturing)
            root.shortcutClient.cancelCapture()
    }

    Connections {
        target: root.shortcutClient

        function onCaptured(key) {
            if (key === "") {
                root.captureTarget = ""
                return
            }
            root.message = ""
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

        RowLayout {
            objectName: "shortcutMessage"
            Layout.fillWidth: true
            visible: root.message !== ""
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                type: Kirigami.MessageType.Warning
                visible: root.message !== ""
                text: root.message
            }
            ShellToolButton {
                objectName: "dismissShortcutMessage"
                text: qsTr("Close")
                display: AbstractButton.IconOnly
                icon.source: "qrc:/pane/icons/cancel.svg"
                onClicked: root.message = ""
            }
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
                    ShellToolButton {
                        objectName: "addKey-" + row.modelData.id
                        icon.name: "list-add"
                        display: AbstractButton.IconOnly
                        text: qsTr("Add key")
                        enabled: root.shortcutClient.available && !root.shortcutClient.capturing
                        onClicked: root.startCapture(row.modelData.id)
                        SettingsHint {}
                    }
                    ShellToolButton {
                        objectName: "resetKeys-" + row.modelData.id
                        icon.name: "edit-undo"
                        display: AbstractButton.IconOnly
                        text: qsTr("Reset to default")
                        enabled: root.shortcutClient.available && !root.shortcutClient.capturing
                                 && !root.sameKeys(row.modelData.keys, row.modelData.default_keys)
                        onClicked: {
                            root.message = ""
                            root.resetKeys(row.modelData.id)
                        }
                        SettingsHint {}
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Repeater {
                        model: row.modelData.keys

                        delegate: RowLayout {
                            id: chip
                            required property string modelData
                            objectName: "keyChip-" + row.modelData.id + "-" + modelData
                            spacing: 0
                            enabled: !root.shortcutClient.capturing
                            Kirigami.Chip {
                                text: root.displayKey(chip.modelData)
                                interactive: false
                                checkable: false
                                closable: false
                            }
                            ShellToolButton {
                                objectName: "remove-" + chip.objectName
                                text: qsTr("Remove %1").arg(root.displayKey(chip.modelData))
                                display: AbstractButton.IconOnly
                                icon.source: "qrc:/pane/icons/cancel.svg"
                                onClicked: root.removeKey(row.modelData.id, chip.modelData)
                            }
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
                        ShellToolButton {
                            objectName: "cancelCapture-" + row.modelData.id
                            icon.name: "dialog-cancel"
                            display: AbstractButton.IconOnly
                            text: qsTr("Cancel")
                            onClicked: root.shortcutClient.cancelCapture()
                            SettingsHint {}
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

    Dialog {
        id: confirmDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 24)
        background: ShellSurface {}
        objectName: "confirmDialog"
        title: qsTr("Key already in use")
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                text: root.confirmText
                wrapMode: Text.Wrap
            }
        }
        onRejected: root.pendingChanges = null
        onAccepted: root.confirmPending()
        footer: DialogButtonBox {
            background: null
            ShellButton {
                objectName: "confirmMove"
                text: qsTr("Move")
                icon.name: "dialog-ok-apply"
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            ShellButton {
                objectName: "cancelMove"
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
    }
}
