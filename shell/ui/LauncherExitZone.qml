import QtQuick
import QtQuick.Controls

// Exit zone of the launcher (docs/design/LauncherExitZone.md): an opaque
// strip, darker than the sheet, on the edge away from the bar. The
// launcher still covers the whole screen; nothing behind it shows. A tap
// anywhere in the strip closes the launcher; the Close button in its
// middle marks it. A swipe that starts here does not close (DismissArea).
DismissArea {
    id: zone
    objectName: "launcherExitZone"
    // Side the sheet is on, and its corner radius: the strip colour reaches
    // under the sheet's rounded corners so nothing behind the launcher
    // shows there. Declare the zone before the sheet so the sheet covers it.
    required property bool sheetAbove
    property int sheetRadius: 0
    Rectangle {
        objectName: "launcherExitZoneBackground"
        anchors.fill: parent
        anchors.topMargin: zone.sheetAbove ? -zone.sheetRadius : 0
        anchors.bottomMargin: zone.sheetAbove ? 0 : -zone.sheetRadius
        color: "#0f1115"
    }
    Button {
        id: close
        objectName: "launcherExitButton"
        anchors.centerIn: parent
        text: qsTr("Close")
        icon.name: "window-close"
        icon.color: "#ffffff"
        icon.width: 24
        icon.height: 24
        display: AbstractButton.TextBesideIcon
        // Keep a click from leaving focus here, where Space on the next
        // open would close the launcher.
        focusPolicy: Qt.TabFocus
        spacing: 10
        leftPadding: 20
        rightPadding: 24
        topPadding: 10
        bottomPadding: 10
        font.pixelSize: 16
        palette.buttonText: "#ffffff"
        background: Rectangle {
            radius: height / 2
            color: close.down ? "#4dffffff" : close.hovered ? "#3dffffff" : "#2effffff"
            border.color: close.visualFocus ? "#ffffff" : "#70ffffff"
            border.width: close.visualFocus ? 2 : 1
        }
        onClicked: zone.dismissed()
    }
}
