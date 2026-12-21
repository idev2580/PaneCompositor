// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Full-screen overlay asking for the password polkit needs. The C++ side
// makes this window a layer-shell overlay surface with exclusive
// keyboard focus and shows it only while request.active is true.
Window {
    id: dialog
    required property var request
    // ColorSchemeClient: the colour scheme stored by the settings daemon
    // (requirement 23). Null keeps the defaults, dark and purple.
    property var colors: null
    visible: false
    // Dims the screen behind the card.
    color: Theme.scrim
    Binding {
        target: Theme
        property: "dark"
        when: dialog.colors !== null
        value: dialog.colors ? dialog.colors.colorScheme !== "light" : true
    }
    Binding {
        target: Theme
        property: "mainColor"
        when: dialog.colors !== null
        value: dialog.colors && dialog.colors.mainColor === "blue" ? "blue" : "purple"
    }
    // Same palette roles as the shell panels (shell/ui/PanelWindow.qml),
    // except highlight: the dialog has no flat or tool buttons, so the focus
    // outline can be the focus ring colour, which also shows on the
    // highlighted Authenticate button.
    palette.window: Theme.background
    palette.base: Theme.surface
    palette.alternateBase: Theme.surface
    palette.button: Theme.surface
    palette.brightText: Theme.textOnAccent
    palette.dark: Theme.accent
    palette.mid: Theme.surfacePressed
    palette.midlight: Theme.surfacePressed
    palette.light: Theme.surfaceHover
    palette.shadow: Theme.shadow
    palette.highlight: Theme.focusRing
    palette.highlightedText: Theme.text
    palette.placeholderText: Theme.textSecondary
    palette.toolTipBase: Theme.surface
    palette.toolTipText: Theme.text
    palette.link: Theme.accentText
    palette.active.windowText: Theme.text
    palette.active.text: Theme.text
    palette.active.buttonText: Theme.text
    palette.inactive.windowText: Theme.text
    palette.inactive.text: Theme.text
    palette.inactive.buttonText: Theme.text
    palette.disabled.windowText: Theme.textDisabled
    palette.disabled.text: Theme.textDisabled
    palette.disabled.buttonText: Theme.textDisabled
    title: qsTr("Authentication Required")
    onVisibleChanged: if (visible) responseField.forceActiveFocus()

    Connections {
        target: dialog.request
        function onChanged() {
            if (dialog.request.waitingForResponse) {
                responseField.text = ""
                responseField.forceActiveFocus()
            }
        }
    }

    Shortcut {
        sequence: StandardKey.Cancel
        onActivated: dialog.request.cancel()
    }

    Rectangle {
        objectName: "authenticationCard"
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 440)
        height: content.implicitHeight + 48
        radius: 12
        color: palette.window

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 24
            spacing: 12

            Label {
                text: qsTr("Authentication Required")
                font.bold: true
                font.pixelSize: 18
            }
            Label {
                objectName: "authenticationMessage"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: dialog.request.message
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WrapAnywhere
                color: Theme.textSecondary
                font.pixelSize: 11
                text: dialog.request.actionId
            }
            ComboBox {
                objectName: "identityChooser"
                Layout.fillWidth: true
                visible: dialog.request.identities.length > 1
                model: dialog.request.identities
                currentIndex: dialog.request.selectedIdentity
                onActivated: function(index) { dialog.request.selectIdentity(index) }
            }
            Label {
                visible: dialog.request.identities.length === 1
                text: dialog.request.identities.length === 1 ? dialog.request.identities[0] : ""
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: dialog.request.prompt
            }
            TextField {
                id: responseField
                // Selection on the main colour: the palette's highlight is
                // the focus ring colour.
                selectionColor: Theme.accent
                selectedTextColor: Theme.textOnAccent
                objectName: "responseField"
                Layout.fillWidth: true
                enabled: dialog.request.waitingForResponse
                echoMode: dialog.request.echo ? TextInput.Normal : TextInput.Password
                onAccepted: authenticateButton.clicked()
            }
            Label {
                objectName: "authenticationError"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: text !== ""
                color: Theme.error
                text: dialog.request.errorText
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: text !== ""
                text: dialog.request.infoText
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Button {
                    objectName: "cancelButton"
                    text: qsTr("Cancel")
                    onClicked: dialog.request.cancel()
                }
                Button {
                    id: authenticateButton
                    objectName: "authenticateButton"
                    text: qsTr("Authenticate")
                    // The main action, drawn in the main colour.
                    highlighted: true
                    // Pressed: a darker main colour, so the white text keeps
                    // its contrast (the default blends in the surface shade).
                    palette.mid: Theme.accentPressed
                    enabled: dialog.request.waitingForResponse
                    onClicked: {
                        dialog.request.submit(responseField.text)
                        responseField.text = ""
                    }
                }
            }
        }
    }
}
