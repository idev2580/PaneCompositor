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
    visible: false
    color: "#99000000"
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
                opacity: 0.6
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
                color: "#d32f2f"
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
