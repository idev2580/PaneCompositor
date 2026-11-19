import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Global shell chrome policy. Every change applies immediately through
// the daemon and the shell picks it up live.
GroupBox {
    id: root

    required property var shellClient

    title: qsTr("Top Bar")

    ScrollView {
        anchors.fill: parent

        ColumnLayout {
            width: root.width - 24
            spacing: 10

            RowLayout {
                enabled: root.shellClient.available
                Label {
                    text: qsTr("Bar position")
                    Layout.fillWidth: true
                }
                ComboBox {
                    objectName: "barPositionCombo"
                    textRole: "text"
                    valueRole: "value"
                    model: [
                        { value: "top", text: qsTr("Top") },
                        { value: "bottom", text: qsTr("Bottom") }
                    ]
                    currentValue: root.shellClient.barPosition
                    onActivated: root.shellClient.setBarPosition(currentValue)
                }
            }
            RowLayout {
                enabled: root.shellClient.available
                Label {
                    text: qsTr("Show bar on")
                    Layout.fillWidth: true
                }
                ComboBox {
                    objectName: "barMonitorsCombo"
                    textRole: "text"
                    valueRole: "value"
                    model: [
                        { value: "primary", text: qsTr("Primary monitor only") },
                        { value: "all", text: qsTr("All monitors") }
                    ]
                    currentValue: root.shellClient.barMonitors
                    onActivated: root.shellClient.setBarMonitors(currentValue)
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.italic: true
                text: qsTr("The bar moves to the chosen edge and appears on the chosen monitors immediately.")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: !root.shellClient.available
                text: qsTr("Settings daemon unavailable.")
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }
}
