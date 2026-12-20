import QtQuick

// A tap anywhere on the strip opposite the bar closes the launcher.
// DismissArea ignores swipes.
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
}
