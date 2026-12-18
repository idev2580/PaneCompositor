import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Global touchpad policy. Every change applies immediately through
// the daemon. One finger taps left-click, two fingers right-click.
Kirigami.ScrollablePage {
    id: root

    required property var inputClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false

    signal backClicked

    title: qsTr("Inputs")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Touchpad")
        }
        Switch {
            objectName: "tapToClickSwitch"
            Kirigami.FormData.label: qsTr("Tap to click:")
            enabled: root.inputClient.available
            checked: root.inputClient.tapToClick
            onClicked: root.inputClient.setTapToClick(checked)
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
    }
}
