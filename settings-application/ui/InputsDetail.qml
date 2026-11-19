import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Global touchpad policy. Every change applies immediately through
// the daemon. One finger taps left-click, two fingers right-click.
GroupBox {
    id: root

    required property var inputClient

    title: qsTr("Touchpad")

    ScrollView {
        anchors.fill: parent

        ColumnLayout {
            width: root.width - 24
            spacing: 10

            RowLayout {
                enabled: root.inputClient.available
                Label {
                    text: qsTr("Tap to click")
                    Layout.fillWidth: true
                }
                Switch {
                    objectName: "tapToClickSwitch"
                    checked: root.inputClient.tapToClick
                    onClicked: root.inputClient.setTapToClick(checked)
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.italic: true
                text: qsTr("One-finger tap clicks left, two-finger tap clicks right.")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: !root.inputClient.available
                text: qsTr("Settings daemon unavailable.")
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }
}
