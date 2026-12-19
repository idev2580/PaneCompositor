import QtQuick
import QtQuick.Controls

// Exit zone of the launcher (docs/design/LauncherExitZone.md): the strip
// outside the launcher sheet, where the desktop shows through dimmed. A
// tap anywhere in it closes the launcher; the Close button in its middle
// marks it. A swipe that starts here does not close (DismissArea).
DismissArea {
    id: zone
    objectName: "launcherExitZone"
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Close")
    Rectangle {
        anchors.fill: parent
        color: "#99000000"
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
