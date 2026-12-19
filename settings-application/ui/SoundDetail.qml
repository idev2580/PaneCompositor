pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Sound settings: every output device (speakers, headphones) and every
// input device (microphones), each with its volume and mute, and which
// one of each is used by default.
// Daemon methods: docs/controls/QuickControlsDbus.md (Audio).
Kirigami.ScrollablePage {
    id: root

    // DaemonObject for /org/pane/Settings/Audio.
    required property var audio
    property bool showBack: false
    signal backClicked

    property bool available: false
    // Rows {device, label, default, volume, muted}.
    property var outputs: []
    property var inputs: []

    function devices(listMethod, volumeMethod, mutedMethod) {
        return (audio.call(listMethod) || []).map(each => Object.assign({}, each, {
            volume: audio.call(volumeMethod, [each.device]),
            muted: audio.call(mutedMethod, [each.device]) === true
        }))
    }
    function reload() {
        available = audio.call("GetAvailable") === true
        outputs = devices("GetDevices", "GetVolume", "GetMuted")
        inputs = devices("GetInputDevices", "GetInputVolume", "GetInputMuted")
    }

    title: qsTr("Sound")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Component.onCompleted: reload()
    // Daemon signals come in bursts (one per changed device); re-read once,
    // and not while a slider is held.
    Timer {
        id: reloadLater
        interval: 150
        onTriggered: outputList.dragging + inputList.dragging > 0 ? restart() : root.reload()
    }
    Connections {
        target: root.audio
        function onDaemonSignal(name, args) { reloadLater.restart() }
        function onRestarted() { root.reload() }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing * 2
        Label {
            visible: !root.available
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.audio.available ? qsTr("No sound server.") : qsTr("Settings daemon unavailable.")
        }
        SoundDeviceList {
            id: outputList
            objectName: "soundOutputs"
            visible: root.available
            audio: root.audio
            onChanged: root.reload()
            heading: qsTr("Output")
            rows: root.outputs
            setDefault: "SetDefaultDevice"
            setVolume: "SetVolume"
            setMuted: "SetMuted"
        }
        SoundDeviceList {
            id: inputList
            objectName: "soundInputs"
            visible: root.available
            audio: root.audio
            onChanged: root.reload()
            heading: qsTr("Input")
            rows: root.inputs
            setDefault: "SetDefaultInputDevice"
            setVolume: "SetInputVolume"
            setMuted: "SetInputMuted"
        }
    }
}
