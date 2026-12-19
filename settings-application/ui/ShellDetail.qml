import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Global shell chrome policy. Every change applies immediately through
// the daemon and the shell picks it up live.
Kirigami.ScrollablePage {
    id: root

    required property var shellClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Shell")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Top Bar")
        }
        ComboBox {
            objectName: "barPositionCombo"
            Kirigami.FormData.label: qsTr("Bar position:")
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "top", text: qsTr("Top") },
                { value: "bottom", text: qsTr("Bottom") }
            ]
            currentValue: root.shellClient.barPosition
            onActivated: root.shellClient.setBarPosition(currentValue)
        }
        ComboBox {
            objectName: "barMonitorsCombo"
            Kirigami.FormData.label: qsTr("Show bar on:")
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "primary", text: qsTr("Primary monitor only") },
                { value: "all", text: qsTr("All monitors") }
            ]
            currentValue: root.shellClient.barMonitors
            onActivated: root.shellClient.setBarMonitors(currentValue)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("The bar moves to the chosen edge and appears on the chosen monitors immediately.")
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Colors")
        }
        ComboBox {
            objectName: "colorSchemeCombo"
            Kirigami.FormData.label: qsTr("Color scheme:")
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "dark", text: qsTr("Dark") },
                { value: "light", text: qsTr("Light") }
            ]
            currentValue: root.shellClient.colorScheme
            onActivated: root.shellClient.setColorScheme(currentValue)
        }
        ComboBox {
            objectName: "mainColorCombo"
            Kirigami.FormData.label: qsTr("Main color:")
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "purple", text: qsTr("Purple") },
                { value: "blue", text: qsTr("Blue") }
            ]
            currentValue: root.shellClient.mainColor
            onActivated: root.shellClient.setMainColor(currentValue)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.shellClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }
}
