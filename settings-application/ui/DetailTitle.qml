// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Page title for category pages: a back button (narrow window only)
// followed by the page title. Used as Kirigami.Page.titleDelegate
// instead of Kirigami's navigation button, which shows nothing when no
// icon theme provides "go-previous-symbolic"; this one draws the
// go-previous icon built into the application.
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
        icon.source: "qrc:/pane/icons/arrow_back.svg"
        display: AbstractButton.IconOnly
        text: qsTr("Back")
        ToolTip.visible: hovered
        ToolTip.text: text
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
