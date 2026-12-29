// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtTest
import "../ui"
import "../../osk/tests/ButtonInput.js" as Input

TestCase {
    id: testCase
    name: "AuthenticationDialog"
    when: windowShown
    SignalSpy { id: contexts; signalName: "contextRequested" }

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
        property int selections: 0
        property int submissions: 0
        signal changed()
        function submit(text) { ++submissions; submitted = text; waitingForResponse = false }
        function cancel() { cancels += 1 }
        function selectIdentity(index) { ++selections; selected = index; selectedIdentity = index }
    }

    QtObject {
        id: fakeColors
        property string colorScheme: "dark"
        property string mainColor: "purple"
    }

    AuthenticationDialog {
        id: dialog
        transientParent: null
        request: request
        width: 800
        height: 600
    }

    function find(name) { return findChild(dialog.contentItem, name) }

    function init() {
        request.submitted = ""
        request.cancels = 0
        request.waitingForResponse = true
        request.selectedIdentity = 0
        request.identities = ["root"]
        dialog.visible = true
        tryCompare(dialog, "visible", true)
    }

    // Restores the default scheme even when test_colorScheme fails halfway.
    function cleanup() {
        find("identityChooser").popup.close()
        tryCompare(find("identityChooser").popup, "visible", false)
        fakeColors.colorScheme = "dark"
        fakeColors.mainColor = "purple"
        dialog.colors = null
    }

    function test_controls_data() {
        return ["authenticateButton", "cancelButton", "disabled", "identityChooser",
                "identity0", "identity1"].map(tag => ({ tag }))
    }

    function test_controls(row) {
        const name = row.tag
        const chooser = find("identityChooser")
        request.identities = ["Demo A", "Demo B"]
        tryVerify(() => chooser.visible && chooser.width > 0)
        verify(waitForPolish(chooser.parent))
        const index = name === "identity0" ? 0 : name === "identity1" ? 1 : -1
        function prepare() {
            request.selectedIdentity = index === 0 ? 1 : 0
            request.selected = -1
            request.selections = request.submissions = request.cancels = 0
            request.waitingForResponse = name !== "disabled"
            request.submitted = ""
            find("responseField").text = "test-only"
            if (index >= 0) {
                if (!chooser.popup.visible) mouseClick(chooser)
                tryCompare(chooser.popup, "opened", true)
                tryVerify(() => findChild(chooser.popup.contentItem, name) !== null)
                return findChild(chooser.popup.contentItem, name)
            }
            if (chooser.popup.visible) chooser.popup.close()
            tryCompare(chooser.popup, "visible", false)
            return find(name === "disabled" ? "authenticateButton" : name)
        }
        function check(left) {
            const submit = left && name === "authenticateButton"
            compare(request.submissions, submit ? 1 : 0)
            compare(request.submitted, submit ? "test-only" : "")
            compare(find("responseField").text, submit ? "" : "test-only")
            compare(request.cancels, left && name === "cancelButton" ? 1 : 0)
            compare(request.selections, left && index >= 0 ? 1 : 0)
            compare(request.selected, left ? index : -1)
            tryCompare(chooser.popup, "visible", index >= 0 ? !left : left && name === "identityChooser")
            compare(find("responseField").enabled, request.waitingForResponse && !chooser.popup.visible)
        }
        Input.exercise(testCase, prepare, check, name !== "disabled", contexts, name === "identityChooser")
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

    function test_keyboard() {
        dialog.requestActivate()
        tryCompare(dialog, "active", true)
        find("cancelButton").forceActiveFocus()
        tryCompare(dialog, "activeFocusItem", find("cancelButton"))
        keyClick(Qt.Key_Space)
        compare(request.cancels, 1)
        const field = find("responseField")
        field.forceActiveFocus()
        field.text = "test-only"
        keyClick(Qt.Key_Return)
        compare(request.submitted, "test-only")
        compare(field.text, "")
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
