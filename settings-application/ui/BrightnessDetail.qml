// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Brightness of every monitor: the built-in panel's backlight and
// external monitors that accept DDC/CI.
// Daemon methods: docs/controls/QuickControlsDbus.md (Brightness).
Kirigami.ScrollablePage {
    id: root

    // DaemonObject for /org/pane/Settings/Brightness.
    required property var brightness
    property bool showBack: false
    signal backClicked

    // Rows {output, label, kind, internal, level}.
    property var devices: []
    // Outputs: the list's model, changed only when a monitor comes or goes
    // (see SoundDeviceList.keys).
    property var keys: []

    function reload() {
        devices = (brightness.call("GetDevices") || []).map(each => Object.assign({}, each, {
            level: brightness.call("GetBrightness", [each.output])
        }))
        const next = devices.map(each => each.output)
        if (JSON.stringify(next) !== JSON.stringify(keys)) keys = next
    }

    title: qsTr("Brightness")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Component.onCompleted: reload()
    Timer {
        id: reloadLater
        interval: 150
        onTriggered: root.reload()
    }
    Connections {
        target: root.brightness
        function onDaemonSignal(name, args) { reloadLater.restart() }
        function onRestarted() { root.reload() }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Label {
            visible: root.keys.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.brightness.available ? qsTr("No monitor with adjustable brightness.")
                : qsTr("Settings daemon unavailable.")
        }
        Repeater {
            objectName: "brightnessDevices"
            model: root.keys
            delegate: ColumnLayout {
                id: row
                required property string modelData
                readonly property var device: root.devices.find(each => each.output === modelData) || ({})
                objectName: "brightness-" + modelData
                Layout.fillWidth: true
                Label {
                    text: row.device.label + (row.device.kind === "ddc" ? "  " + qsTr("(DDC/CI)") : "")
                }
                RowLayout {
                    Layout.fillWidth: true
                    Slider {
                        id: level
                        objectName: "brightnessLevel"
                        Layout.fillWidth: true
                        // Never fully dark: the panel would look switched off.
                        from: 0.01
                        to: 1
                        enabled: row.device.level >= 0
                        onMoved: root.brightness.call("SetBrightness", [row.device.output, value])
                        // The daemon's value, except while the user holds the slider.
                        Binding on value {
                            when: !level.pressed
                            value: Math.max(0.01, row.device.level)
                            restoreMode: Binding.RestoreNone
                        }
                    }
                    Label {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                        text: qsTr("%1%").arg(Math.round(level.value * 100))
                    }
                }
            }
        }
    }
}
