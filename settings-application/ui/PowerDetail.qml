import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Power button and laptop lid actions (one page for both). Every change
// applies immediately through the daemon to the compositor.
// "System default" leaves the event to systemd-logind (logind.conf).
Kirigami.ScrollablePage {
    id: root

    required property var powerClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Power")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Buttons and Lid")
        }
        ComboBox {
            objectName: "powerButtonCombo"
            Kirigami.FormData.label: qsTr("When the power button is pressed:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "system", text: qsTr("System default") },
                { value: "screen_off", text: qsTr("Turn screens off, press again to turn on") }
            ]
            currentValue: root.powerClient.powerButtonAction
            onActivated: root.powerClient.setPowerButtonAction(currentValue)
        }
        ComboBox {
            objectName: "lidCloseCombo"
            Kirigami.FormData.label: qsTr("When the laptop lid is closed:")
            enabled: root.powerClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "system", text: qsTr("System default") },
                { value: "screen_off", text: qsTr("Turn the built-in screen off") },
                { value: "ignore", text: qsTr("Do nothing") }
            ]
            currentValue: root.powerClient.lidCloseAction
            onActivated: root.powerClient.setLidCloseAction(currentValue)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("System default leaves the event to systemd-logind (usually power off for the button and suspend for the lid). Opening the lid turns the screen back on.")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.powerClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }
}
