// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtTest
import "../ui"

TestCase {
    id: testCase
    name: "AuthenticationDialog"
    when: windowShown

    QtObject {
        id: request
        property bool active: true
        property string message: "Adding a connection for all users requires authentication."
        property string actionId: "org.freedesktop.NetworkManager.settings.modify.system"
        property var identities: ["root"]
        property int selectedIdentity: 0
        property string prompt: "Password: "
        property bool echo: false
        property bool waitingForResponse: true
        property string errorText: ""
        property string infoText: ""
        property string submitted: ""
        property int cancels: 0
        property int selected: -1
        signal changed()
        function submit(text) { submitted = text; waitingForResponse = false }
        function cancel() { cancels += 1 }
        function selectIdentity(index) { selected = index }
    }

    QtObject {
        id: fakeColors
        property string colorScheme: "dark"
        property string mainColor: "purple"
    }

    AuthenticationDialog {
        id: dialog
        request: request
        width: 800
        height: 600
    }

    function find(name) { return findChild(dialog.contentItem, name) }

    function init() {
        request.submitted = ""
        request.cancels = 0
        request.waitingForResponse = true
        request.identities = ["root"]
        dialog.visible = true
        tryCompare(dialog, "visible", true)
    }

    // Restores the default scheme even when test_colorScheme fails halfway.
    function cleanup() {
        fakeColors.colorScheme = "dark"
        fakeColors.mainColor = "purple"
        dialog.colors = null
    }

    function test_submitPassword() {
        const field = find("responseField")
        verify(field.enabled)
        compare(field.echoMode, TextInput.Password)
        field.text = "secret"
        mouseClick(find("authenticateButton"))
        compare(request.submitted, "secret")
        compare(field.text, "")
        verify(!find("authenticateButton").enabled)
    }

    function test_cancel() {
        mouseClick(find("cancelButton"))
        compare(request.cancels, 1)
    }

    function test_identityChooserOnlyForSeveral() {
        verify(!find("identityChooser").visible)
        request.identities = ["root", "admin (admin)"]
        verify(find("identityChooser").visible)
    }

    // Requirement 23: the dialog follows the stored colour scheme.
    function test_colorScheme() {
        const card = find("authenticationCard")
        verify(Theme.dark)
        const darkBackground = Theme.background.toString()
        verify(Qt.colorEqual(card.color, darkBackground))
        dialog.colors = fakeColors
        fakeColors.colorScheme = "light"
        verify(!Theme.dark)
        verify(Qt.colorEqual(card.color, Theme.background))
        verify(!Qt.colorEqual(card.color, darkBackground))
        const purple = Theme.accent.toString()
        fakeColors.mainColor = "blue"
        compare(Theme.mainColor, "blue")
        verify(!Qt.colorEqual(Theme.accent, purple))
        verify(Qt.colorEqual(find("authenticateButton").palette.dark, Theme.accent))
        const field = find("responseField")
        verify(Qt.colorEqual(field.selectionColor, Theme.accent))
        verify(Qt.colorEqual(field.selectedTextColor, Theme.textOnAccent))
    }

    function test_errorShown() {
        const error = find("authenticationError")
        verify(!error.visible)
        request.errorText = "Authentication failed. Try again."
        verify(error.visible)
        request.errorText = ""
    }
}
