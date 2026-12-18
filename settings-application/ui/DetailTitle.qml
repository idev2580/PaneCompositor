import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Page title for category pages: a text back button (narrow window only)
// followed by the page title. Used as Kirigami.Page.titleDelegate
// instead of Kirigami's icon-only navigation button, which shows nothing
// when no icon theme provides "go-previous-symbolic".
// See docs/design/SettingsAppKirigami.md S4.
RowLayout {
    id: root

    property string text
    property bool showBack: false

    signal backRequested

    Layout.fillWidth: true
    Layout.minimumWidth: 0
    spacing: Kirigami.Units.smallSpacing

    ToolButton {
        objectName: "backButton"
        visible: root.showBack
        text: qsTr("‹ Back")
        onClicked: root.backRequested()
    }
    Kirigami.Heading {
        Layout.fillWidth: true
        maximumLineCount: 1
        elide: Text.ElideRight
        textFormat: Text.PlainText
        text: root.text
    }
}
