// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import org.kde.kirigami as Kirigami

// IPv4 or IPv6 part of ConnectionEditor: method, addresses ("address/prefix"
// one per line), gateway, DNS servers, and whether the DNS servers from
// DHCP are ignored.
Kirigami.FormLayout {
    id: ip

    // "ipv4" or "ipv6": the form keys are prefix + "Method" and so on.
    required property string prefix
    required property var form
    // Bumped by ConnectionEditor when it (re)loads the form: the list
    // fields are filled then, not bound, so typing a separator is kept.
    required property int revision
    onRevisionChanged: fill()
    Component.onCompleted: fill()
    function fill() {
        addresses.text = (form[prefix + "Addresses"] || []).join("\n")
        dns.text = (form[prefix + "Dns"] || []).join(", ")
    }
    signal edited(string key, var value)

    readonly property bool v6: prefix === "ipv6"
    readonly property string method: form[prefix + "Method"] || "auto"
    // Addresses and a gateway only mean something for manual (and, for
    // extra addresses, automatic) configuration.
    readonly property bool takesAddresses: method === "manual" || method === "auto" || method === "dhcp"

    function lines(text) {
        return text.split(/[\n,]/).map(each => each.trim()).filter(each => each !== "")
    }

    Kirigami.Separator {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: ip.v6 ? qsTr("IPv6") : qsTr("IPv4")
    }
    ShellComboBox {
        objectName: ip.prefix + "Method"
        Kirigami.FormData.label: qsTr("Method:")
        textRole: "text"
        valueRole: "value"
        model: ip.v6 ? [
            { value: "auto", text: qsTr("Automatic") },
            { value: "dhcp", text: qsTr("Automatic, DHCP only") },
            { value: "manual", text: qsTr("Manual") },
            { value: "link-local", text: qsTr("Link-local only") },
            { value: "shared", text: qsTr("Shared to other computers") },
            { value: "ignore", text: qsTr("Ignored") },
            { value: "disabled", text: qsTr("Disabled") }
        ] : [
            { value: "auto", text: qsTr("Automatic (DHCP)") },
            { value: "manual", text: qsTr("Manual") },
            { value: "link-local", text: qsTr("Link-local only") },
            { value: "shared", text: qsTr("Shared to other computers") },
            { value: "disabled", text: qsTr("Disabled") }
        ]
        currentIndex: Math.max(0, indexOfValue(ip.method))
        onActivated: ip.edited(ip.prefix + "Method", currentValue)
    }
    TextArea {
        background: ShellFieldBackground {}
        id: addresses
        objectName: ip.prefix + "Addresses"
        visible: ip.takesAddresses
        Kirigami.FormData.label: ip.method === "manual" ? qsTr("Addresses:") : qsTr("Extra addresses:")
        placeholderText: ip.v6 ? "2001:db8::10/64" : "192.168.0.10/24"
        implicitWidth: Kirigami.Units.gridUnit * 14
        onTextChanged: if (activeFocus) ip.edited(ip.prefix + "Addresses", ip.lines(text))
    }
    TextField {
        background: ShellFieldBackground {}
        objectName: ip.prefix + "Gateway"
        visible: ip.takesAddresses
        Kirigami.FormData.label: qsTr("Gateway:")
        text: ip.form[ip.prefix + "Gateway"] || ""
        onTextEdited: ip.edited(ip.prefix + "Gateway", text)
    }
    TextField {
        background: ShellFieldBackground {}
        id: dns
        objectName: ip.prefix + "Dns"
        visible: ip.method !== "disabled" && ip.method !== "ignore"
        Kirigami.FormData.label: qsTr("DNS servers:")
        placeholderText: ip.v6 ? "2001:4860:4860::8888" : "1.1.1.1, 8.8.8.8"
        onTextEdited: ip.edited(ip.prefix + "Dns", ip.lines(text))
    }
    CheckBox {
        down: pressed || input1.pressed
        ClickArea { id: input1; anchors.fill: parent; target: parent }
        objectName: ip.prefix + "IgnoreAutoDns"
        visible: ip.method === "auto" || ip.method === "dhcp"
        Kirigami.FormData.label: qsTr("Only these DNS servers:")
        checked: ip.form[ip.prefix + "IgnoreAutoDns"] === true
        onToggled: ip.edited(ip.prefix + "IgnoreAutoDns", checked)
    }
}
