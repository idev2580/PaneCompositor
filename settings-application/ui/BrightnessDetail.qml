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
    // Sliders being dragged (no re-read meanwhile, see SoundDeviceList).
    property int dragging: 0

    function reload() {
        devices = (brightness.call("GetDevices") || []).map(each => Object.assign({}, each, {
            level: brightness.call("GetBrightness", [each.output])
        }))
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
        onTriggered: root.dragging > 0 ? restart() : root.reload()
    }
    Connections {
        target: root.brightness
        function onDaemonSignal(name, args) { reloadLater.restart() }
        function onRestarted() { root.reload() }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Label {
            visible: root.devices.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.brightness.available ? qsTr("No monitor with adjustable brightness.")
                : qsTr("Settings daemon unavailable.")
        }
        Repeater {
            objectName: "brightnessDevices"
            model: root.devices
            delegate: ColumnLayout {
                id: row
                required property var modelData
                objectName: "brightness-" + modelData.output
                Layout.fillWidth: true
                Label {
                    text: row.modelData.label + (row.modelData.kind === "ddc" ? "  " + qsTr("(DDC/CI)") : "")
                }
                RowLayout {
                    Layout.fillWidth: true
                    Slider {
                        objectName: "brightnessLevel"
                        Layout.fillWidth: true
                        // Never fully dark: the panel would look switched off.
                        from: 0.01
                        to: 1
                        enabled: row.modelData.level >= 0
                        value: Math.max(0.01, row.modelData.level)
                        onPressedChanged: root.dragging += pressed ? 1 : -1
                        onMoved: root.brightness.call("SetBrightness", [row.modelData.output, value])
                    }
                    Label {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                        text: qsTr("%1%").arg(Math.round(Math.max(0, row.modelData.level) * 100))
                    }
                }
            }
        }
    }
}
