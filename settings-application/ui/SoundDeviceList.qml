// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// One list of SoundDetail: output or input devices, each with a default
// choice, a volume slider and a mute switch.
ColumnLayout {
    id: list
    // DaemonObject for /org/pane/Settings/Audio.
    required property var audio
    required property string heading
    required property var rows
    // Daemon methods for this kind of device.
    required property string setDefault
    required property string setVolume
    required property string setMuted
    // A device setting changed: re-read every device.
    signal changed
    // Device names: the list's model, changed only when a device comes or
    // goes, so a volume change does not rebuild the rows (and the slider
    // being dragged or the one with the keyboard focus).
    property var keys: []
    function syncKeys() {
        const next = rows.map(each => each.device)
        if (JSON.stringify(next) !== JSON.stringify(keys)) keys = next
    }
    onRowsChanged: syncKeys()
    Component.onCompleted: syncKeys()
    Layout.fillWidth: true
    Kirigami.Heading { level: 3; text: list.heading }
    Label {
        visible: list.rows.length === 0
        text: qsTr("No devices.")
    }
    Repeater {
        model: list.keys
        delegate: GridLayout {
            id: row
            required property string modelData
            readonly property var device: list.rows.find(each => each.device === modelData) || ({})
            objectName: "sound-" + modelData
            Layout.fillWidth: true
            columns: 3
            RadioButton {
                down: pressed || input1.pressed
                ClickArea { id: input1; anchors.fill: parent; target: parent }
                objectName: "soundDefault"
                Layout.columnSpan: 3
                Layout.fillWidth: true
                text: row.device.label
                checked: row.device.default === true
                onToggled: {
                    list.audio.call(list.setDefault, [row.device.device])
                    list.changed()
                }
            }
            Slider {
                id: volume
                objectName: "soundVolume"
                Layout.fillWidth: true
                from: 0
                to: 1
                enabled: row.device.volume >= 0
                onMoved: list.audio.call(list.setVolume, [row.device.device, value])
                // The daemon's value, except while the user holds the slider.
                Binding on value {
                    when: !volume.pressed
                    value: Math.max(0, row.device.volume)
                    restoreMode: Binding.RestoreNone
                }
            }
            Label {
                Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                text: qsTr("%1%").arg(Math.round(volume.value * 100))
            }
            SettingsSwitch {
                objectName: "soundMute"
                text: qsTr("Mute")
                checked: row.device.muted
                onToggled: {
                    list.audio.call(list.setMuted, [row.device.device, checked])
                    checked = Qt.binding(() => row.device.muted)
                    list.changed()
                }
            }
        }
    }
}
