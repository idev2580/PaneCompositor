// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Editor of one network connection, or of a new Wi-Fi connection. Shows
// the connection's current state (addresses, signal) when it is in use,
// and every setting of ConnectionForm in the daemon: general (name,
// automatic connection, priority, users, metered), Wi-Fi (SSID, hidden,
// MAC address), security (WEP, WPA/WPA2/WPA3 Personal, Enhanced Open,
// WPA/WPA2 Enterprise with PEAP, TTLS or PWD) and IPv4/IPv6.
// The password is never read unless "show" is pressed, and is only sent
// when it was typed.
ColumnLayout {
    id: editor

    // DaemonObject for /org/pane/Settings/Network.
    required property var network
    // Saved connection to edit, or "" for a new Wi-Fi connection.
    required property string uuid
    // NetworkDetail's networks row of the new network (null when editing).
    required property var newNetwork
    signal closed
    signal added(string uuid)

    readonly property bool isNew: uuid === ""
    // The form being edited (daemon keys, see ConnectionForm.hpp).
    property var form: ({})
    // GetConnectionDetails, while the connection is in use.
    property var details: ({})
    property string error: ""
    property bool saving: false
    property bool passwordLoaded: false
    // Bumped on every load(), see IpSettings.revision.
    property int revision: 0

    function securityOf(row) {
        if (!row.secured) return "none"
        if (row.enterprise) return "eap"
        if (!row.needsPassword) return "owe"
        return row.passwordKind === "sae" ? "sae" : row.passwordKind === "wep" ? "wep" : "psk"
    }
    function load() {
        error = ""
        passwordLoaded = false
        passwordField.text = ""
        passwordField.edited = false
        passwordReveal.checked = false
        if (isNew) {
            const row = newNetwork || ({})
            form = {
                type: "wifi", name: row.ssid || "", ssid: row.ssid || "",
                hidden: row.hidden === true, autoconnect: true, priority: 0,
                allUsers: true, metered: "default", macAddress: "default",
                security: securityOf(row), passwordStorage: "system",
                eapMethod: "peap", phase2: "mschapv2", identity: "", anonymousIdentity: "",
                caCert: "", domain: "",
                ipv4Method: "auto", ipv4Addresses: [], ipv4Gateway: "", ipv4Dns: [], ipv4IgnoreAutoDns: false,
                ipv6Method: "auto", ipv6Addresses: [], ipv6Gateway: "", ipv6Dns: [], ipv6IgnoreAutoDns: false
            }
            details = ({})
        } else {
            form = network.call("GetConnectionSettings", [uuid]) || ({})
            details = network.call("GetConnectionDetails", [uuid]) || ({})
        }
        ++revision
    }
    // Sets one form key; the whole object is replaced so bindings update.
    function set(key, value) {
        const copy = Object.assign({}, form)
        copy[key] = value
        form = copy
        error = ""
    }
    function save() {
        const sent = Object.assign({}, form)
        if (hasPassword && passwordField.text !== "" && !(passwordLoaded && !passwordField.edited))
            sent.password = passwordField.text
        saving = true
        if (isNew) {
            const reply = network.call("AddWifiConnection", [sent]) || ({error: qsTr("Settings daemon unavailable.")})
            if (reply.error) {
                saving = false
                error = reply.error
                return
            }
            pendingUuid = reply.uuid
        } else {
            const reply = network.call("UpdateConnection", [uuid, sent])
            if (reply === undefined || reply !== "") {
                saving = false
                error = reply === undefined ? qsTr("Settings daemon unavailable.") : reply
                return
            }
            pendingUuid = uuid
        }
    }
    // Connection whose ConnectionUpdateFinished is awaited.
    property string pendingUuid: ""

    // Loaded when created, and again when another connection or network
    // is chosen while the editor stays open.
    property bool ready: false
    Component.onCompleted: { ready = true; load() }
    onUuidChanged: if (ready) load()
    onNewNetworkChanged: if (ready && isNew) load()
    Connections {
        target: editor.network
        function onDaemonSignal(name, args) {
            if (name === "ConnectionUpdateFinished" && args[0] === editor.pendingUuid) {
                editor.saving = false
                editor.pendingUuid = ""
                editor.error = args[1]
                if (args[1] === "" && editor.isNew) editor.added(args[0])
                else if (args[1] === "") editor.load()
            } else if (name === "ConnectionsChanged" && !editor.isNew) {
                editor.details = editor.network.call("GetConnectionDetails", [editor.uuid]) || ({})
            }
        }
        function onReplied(tag, value, error) {
            if (tag !== "secret:" + editor.uuid) return
            if (error !== "") {
                editor.error = qsTr("Could not read the password: %1").arg(error)
                passwordReveal.checked = false
                return
            }
            passwordField.text = value
            passwordField.edited = false
            editor.passwordLoaded = true
        }
    }

    readonly property bool isWifi: form.type === "wifi"
    readonly property bool hasPassword: isWifi && ["wep", "psk", "sae", "eap"].includes(form.security)
    readonly property bool inUse: details.state === "connected"

    Kirigami.InlineMessage {
        objectName: "connectionError"
        Layout.fillWidth: true
        type: Kirigami.MessageType.Error
        visible: editor.error !== ""
        text: editor.error
    }

    Kirigami.FormLayout {
        id: mainForm
        Layout.fillWidth: true

        // Current state ------------------------------------------------
        Kirigami.Separator {
            visible: editor.inUse
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Current Connection")
        }
        Label {
            visible: editor.inUse
            Kirigami.FormData.label: qsTr("Interface:")
            text: (editor.details.interface || "") + (editor.details.hwAddress ? "  " + editor.details.hwAddress : "")
        }
        Label {
            visible: editor.inUse && editor.details.strength !== undefined
            Kirigami.FormData.label: qsTr("Signal:")
            text: qsTr("%1% \u00B7 %2 GHz \u00B7 %3 Mbit/s \u00B7 %4")
                .arg(editor.details.strength).arg(((editor.details.frequency || 0) / 1000).toFixed(1))
                .arg(Math.round((editor.details.bitrate || 0) / 1000)).arg(editor.details.security || "")
        }
        Label {
            objectName: "currentIpv4"
            visible: editor.inUse
            Kirigami.FormData.label: qsTr("IPv4:")
            text: (editor.details.ipv4Addresses || []).join("\n")
                + (editor.details.ipv4Gateway ? "\n" + qsTr("Gateway %1").arg(editor.details.ipv4Gateway) : "")
                + ((editor.details.ipv4Dns || []).length ? "\n" + qsTr("DNS %1").arg(editor.details.ipv4Dns.join(", ")) : "")
        }
        Label {
            visible: editor.inUse && (editor.details.ipv6Addresses || []).length > 0
            Kirigami.FormData.label: qsTr("IPv6:")
            text: (editor.details.ipv6Addresses || []).join("\n")
                + (editor.details.ipv6Gateway ? "\n" + qsTr("Gateway %1").arg(editor.details.ipv6Gateway) : "")
        }

        // General ------------------------------------------------------
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("General")
        }
        TextField {
            background: ShellFieldBackground {}
            objectName: "connectionName"
            Kirigami.FormData.label: qsTr("Name:")
            text: editor.form.name || ""
            onTextEdited: editor.set("name", text)
        }
        CheckBox {
            down: pressed || input1.pressed
            ClickArea { id: input1; anchors.fill: parent; target: parent }
            objectName: "connectionAutoconnect"
            Kirigami.FormData.label: qsTr("Connect automatically:")
            checked: editor.form.autoconnect === true
            onToggled: editor.set("autoconnect", checked)
        }
        SettingsSpinBox {
            objectName: "connectionPriority"
            Kirigami.FormData.label: qsTr("Priority:")
            enabled: editor.form.autoconnect === true
            from: -999
            to: 999
            value: editor.form.priority || 0
            onValueModified: editor.set("priority", value)
        }
        CheckBox {
            down: pressed || input2.pressed
            ClickArea { id: input2; anchors.fill: parent; target: parent }
            objectName: "connectionAllUsers"
            Kirigami.FormData.label: qsTr("All users may connect:")
            checked: editor.form.allUsers === true
            onToggled: editor.set("allUsers", checked)
        }
        ShellComboBox {
            objectName: "connectionMetered"
            Kirigami.FormData.label: qsTr("Metered:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "default", text: qsTr("Automatic") },
                { value: "yes", text: qsTr("Yes") },
                { value: "no", text: qsTr("No") }
            ]
            currentIndex: Math.max(0, indexOfValue(editor.form.metered))
            onActivated: editor.set("metered", currentValue)
        }

        // Wi-Fi --------------------------------------------------------
        Kirigami.Separator {
            visible: editor.isWifi
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Wi-Fi")
        }
        TextField {
            background: ShellFieldBackground {}
            objectName: "connectionSsid"
            visible: editor.isWifi
            Kirigami.FormData.label: qsTr("Network name (SSID):")
            text: editor.form.ssid || ""
            onTextEdited: {
                // A new connection is named after its network until renamed.
                if (editor.isNew && editor.form.name === editor.form.ssid) editor.set("name", text)
                editor.set("ssid", text)
            }
        }
        CheckBox {
            down: pressed || input3.pressed
            ClickArea { id: input3; anchors.fill: parent; target: parent }
            objectName: "connectionHidden"
            visible: editor.isWifi
            Kirigami.FormData.label: qsTr("Hidden network:")
            checked: editor.form.hidden === true
            onToggled: editor.set("hidden", checked)
        }
        ShellComboBox {
            objectName: "connectionMac"
            visible: editor.form.type === "wifi" || editor.form.type === "ethernet"
            Kirigami.FormData.label: qsTr("MAC address:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "default", text: qsTr("Default") },
                { value: "permanent", text: qsTr("Permanent (the device's own)") },
                { value: "preserve", text: qsTr("Keep the current one") },
                { value: "random", text: qsTr("Random on every connection") },
                { value: "stable", text: qsTr("Random, stable for this network") }
            ].concat(editor.form.macAddress === "other" ? [{ value: "other", text: qsTr("Fixed address (kept)") }] : [])
            currentIndex: Math.max(0, indexOfValue(editor.form.macAddress))
            onActivated: editor.set("macAddress", currentValue)
        }

        // Security -----------------------------------------------------
        Kirigami.Separator {
            visible: editor.isWifi
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Security")
        }
        ShellComboBox {
            objectName: "connectionSecurity"
            visible: editor.isWifi
            Kirigami.FormData.label: qsTr("Security:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "none", text: qsTr("None") },
                { value: "owe", text: qsTr("Enhanced Open (OWE)") },
                { value: "wep", text: qsTr("WEP") },
                { value: "psk", text: qsTr("WPA/WPA2 Personal") },
                { value: "sae", text: qsTr("WPA3 Personal") },
                { value: "eap", text: qsTr("WPA/WPA2 Enterprise") }
            ].concat(editor.form.security === "other" ? [{ value: "other", text: qsTr("Other (kept as it is)") }] : [])
            currentIndex: Math.max(0, indexOfValue(editor.form.security))
            onActivated: editor.set("security", currentValue)
        }
        ShellComboBox {
            objectName: "connectionEapMethod"
            visible: editor.isWifi && editor.form.security === "eap"
            Kirigami.FormData.label: qsTr("Authentication:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "peap", text: qsTr("Protected EAP (PEAP)") },
                { value: "ttls", text: qsTr("Tunneled TLS (TTLS)") },
                { value: "pwd", text: qsTr("PWD") }
            ]
            currentIndex: Math.max(0, indexOfValue(editor.form.eapMethod))
            onActivated: editor.set("eapMethod", currentValue)
        }
        ShellComboBox {
            objectName: "connectionPhase2"
            visible: editor.isWifi && editor.form.security === "eap" && editor.form.eapMethod !== "pwd"
            Kirigami.FormData.label: qsTr("Inner authentication:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "mschapv2", text: "MSCHAPv2" },
                { value: "mschap", text: "MSCHAP" },
                { value: "pap", text: "PAP" },
                { value: "chap", text: "CHAP" },
                { value: "gtc", text: "GTC" },
                { value: "md5", text: "MD5" }
            ]
            currentIndex: Math.max(0, indexOfValue(editor.form.phase2))
            onActivated: editor.set("phase2", currentValue)
        }
        TextField {
            background: ShellFieldBackground {}
            objectName: "connectionIdentity"
            visible: editor.isWifi && editor.form.security === "eap"
            Kirigami.FormData.label: qsTr("Username:")
            text: editor.form.identity || ""
            onTextEdited: editor.set("identity", text)
        }
        TextField {
            background: ShellFieldBackground {}
            visible: editor.isWifi && editor.form.security === "eap" && editor.form.eapMethod !== "pwd"
            Kirigami.FormData.label: qsTr("Anonymous identity:")
            text: editor.form.anonymousIdentity || ""
            onTextEdited: editor.set("anonymousIdentity", text)
        }
        TextField {
            background: ShellFieldBackground {}
            visible: editor.isWifi && editor.form.security === "eap" && editor.form.eapMethod !== "pwd"
            Kirigami.FormData.label: qsTr("CA certificate file:")
            placeholderText: qsTr("/path/to/ca.pem (empty: do not check)")
            text: editor.form.caCert || ""
            onTextEdited: editor.set("caCert", text)
        }
        TextField {
            background: ShellFieldBackground {}
            visible: editor.isWifi && editor.form.security === "eap" && editor.form.eapMethod !== "pwd"
            Kirigami.FormData.label: qsTr("Server domain:")
            text: editor.form.domain || ""
            onTextEdited: editor.set("domain", text)
        }
        RowLayout {
            visible: editor.hasPassword
            Kirigami.FormData.label: qsTr("Password:")
            TextField {
                background: ShellFieldBackground {}
                id: passwordField
                objectName: "connectionPassword"
                // false once typed into after the saved password was shown.
                property bool edited: false
                Layout.fillWidth: true
                echoMode: passwordReveal.checked ? TextInput.Normal : TextInput.Password
                placeholderText: editor.isNew ? "" : qsTr("Unchanged")
                onTextEdited: { edited = true; editor.error = "" }
            }
            ShellToolButton {
                id: passwordReveal
                objectName: "connectionPasswordReveal"
                checkable: true
                icon.source: checked ? "qrc:/pane/icons/visibility_off.svg" : "qrc:/pane/icons/visibility.svg"
                display: AbstractButton.IconOnly
                text: checked ? qsTr("Hide password") : qsTr("Show password")
                SettingsHint {}
                onToggled: if (checked && !editor.isNew && !editor.passwordLoaded && passwordField.text === "")
                    editor.network.callLater("secret:" + editor.uuid, "GetConnectionSecret", [editor.uuid])
            }
        }
        ShellComboBox {
            objectName: "connectionPasswordStorage"
            visible: editor.hasPassword
            Kirigami.FormData.label: qsTr("Store password:")
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "system", text: qsTr("For all users (NetworkManager)") },
                { value: "user", text: qsTr("For this user only (KWallet)") },
                { value: "ask", text: qsTr("Ask every time") }
            ]
            currentIndex: Math.max(0, indexOfValue(editor.form.passwordStorage))
            onActivated: editor.set("passwordStorage", currentValue)
        }

    }

    // IPv4 / IPv6, aligned with the form above.
    IpSettings {
        objectName: "ipv4Settings"
        Layout.fillWidth: true
        twinFormLayouts: [mainForm]
        prefix: "ipv4"
        form: editor.form
        revision: editor.revision
        onEdited: (key, value) => editor.set(key, value)
    }
    IpSettings {
        objectName: "ipv6Settings"
        Layout.fillWidth: true
        twinFormLayouts: [mainForm]
        prefix: "ipv6"
        form: editor.form
        revision: editor.revision
        onEdited: (key, value) => editor.set(key, value)
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        BusyIndicator {
            objectName: "connectionSaving"
            visible: editor.saving
            running: visible
            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
        }
        ShellButton {
            objectName: "connectionForget"
            visible: !editor.isNew
            icon.source: "qrc:/pane/icons/delete.svg"
            text: qsTr("Forget")
            onClicked: forgetDialog.open()
        }
        ShellButton {
            objectName: "connectionCancel"
            icon.source: "qrc:/pane/icons/cancel.svg"
            text: qsTr("Cancel")
            onClicked: editor.closed()
        }
        ShellButton {
            objectName: "connectionSave"
            enabled: !editor.saving
            icon.source: editor.isNew ? "qrc:/pane/icons/link.svg" : "qrc:/pane/icons/check.svg"
            text: editor.isNew ? qsTr("Connect") : qsTr("Apply")
            onClicked: editor.save()
        }
    }

    Dialog {
        background: ShellSurface {}
        id: forgetDialog
        objectName: "forgetDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 22)
        modal: true
        title: qsTr("Forget %1?").arg(editor.form.name || "")
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("The saved settings and password are deleted.")
            }
        }
        footer: DialogButtonBox {
            background: null
            ShellButton {
                objectName: "forgetConfirm"
                icon.source: "qrc:/pane/icons/delete.svg"
                text: qsTr("Forget")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            ShellButton {
                objectName: "forgetCancel"
                icon.source: "qrc:/pane/icons/cancel.svg"
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: {
            editor.network.call("ForgetConnection", [editor.uuid])
            editor.closed()
        }
    }
}
