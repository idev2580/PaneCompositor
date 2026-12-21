// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Per-output LayerBackground wallpaper window. Configured on LayerBackground
// with exclusive_zone = -1 by DesktopScreens before showing.
Window {
    id: background
    title: qsTr("Pane Shell Desktop Background")
    flags: Qt.FramelessWindowHint
    visible: false

    property string wallpaperType: "color"
    property url wallpaperSource: ""
    property string wallpaperColor: "#17122b"
    property string wallpaperFit: "cover"

    color: wallpaperColor !== "" ? wallpaperColor : Theme.background

    Image {
        id: wallpaperImage
        objectName: "wallpaperImage"
        anchors.fill: parent
        visible: background.wallpaperType === "image" && background.wallpaperSource.toString() !== ""
        source: visible ? background.wallpaperSource : ""
        asynchronous: true
        smooth: true
        clip: true
        fillMode: {
            switch (background.wallpaperFit) {
            case "contain":
                return Image.PreserveAspectFit
            case "stretch":
                return Image.Stretch
            case "center":
                return Image.Pad
            case "tile":
                return Image.Tile
            case "cover":
            default:
                return Image.PreserveAspectCrop
            }
        }
    }
}
