pragma ComponentBehavior: Bound
import QtQuick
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
    // Sliders being dragged; the page does not re-read devices meanwhile
    // (that would rebuild the rows under the finger).
    property int dragging: 0
    Layout.fillWidth: true
    Kirigami.Heading { level: 3; text: list.heading }
    Label {
        visible: list.rows.length === 0
        text: qsTr("No devices.")
    }
    Repeater {
        model: list.rows
        delegate: GridLayout {
            id: row
            required property var modelData
            objectName: "sound-" + modelData.device
            Layout.fillWidth: true
            columns: 3
            RadioButton {
                objectName: "soundDefault"
                Layout.columnSpan: 3
                Layout.fillWidth: true
                text: row.modelData.label
                checked: row.modelData.default === true
                onToggled: {
                    list.audio.call(list.setDefault, [row.modelData.device])
                    list.changed()
                }
            }
            Slider {
                objectName: "soundVolume"
                Layout.fillWidth: true
                Layout.columnSpan: 1
                from: 0
                to: 1
                enabled: row.modelData.volume >= 0
                value: Math.max(0, row.modelData.volume)
                onPressedChanged: list.dragging += pressed ? 1 : -1
                onMoved: list.audio.call(list.setVolume, [row.modelData.device, value])
            }
            Label {
                Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                text: qsTr("%1%").arg(Math.round(Math.max(0, row.modelData.volume) * 100))
            }
            Switch {
                objectName: "soundMute"
                text: qsTr("Mute")
                checked: row.modelData.muted
                onToggled: {
                    list.audio.call(list.setMuted, [row.modelData.device, checked])
                    checked = Qt.binding(() => row.modelData.muted)
                }
            }
        }
    }
}
