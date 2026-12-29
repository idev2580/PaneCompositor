// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// One lock window (docs/design/LockScreen.md 3, mockups in
// docs/design/lockscreen/). Every screen shows all of it (answer 8).
Rectangle {
    id: root
    required property var controller
    property var wallpaper: controller.status.wallpaper
    color: (!timedOut && wallpaper.Color) || Theme.background

    Binding {
        target: Theme
        property: "dark"
        value: root.controller.status.colorScheme !== "light"
    }
    Binding {
        target: Theme
        property: "mainColor"
        value: root.controller.status.mainColor === "blue" ? "blue" : "purple"
    }

    // Start only after the Wayland session-lock role has been installed.
    property bool preparing: false
    property bool timedOut: false
    function loadForm() {
        if (form.status === Loader.Null)
            form.setSource("LockForm.qml", { "controller": controller })
    }
    function prepare() {
        preparing = true
        deadline.start()
        Qt.callLater(showWhenReady)
    }
    function showWhenReady() {
        if (!preparing || wallpaper.Type === undefined) return
        // Build the input controls while the image worker decodes the file.
        loadForm()
        if (background.status === Image.Loading) return
        deadline.stop()
        preparing = false
        root.Window.window.show()
    }
    onWallpaperChanged: {
        if (preparing) Qt.callLater(showWhenReady)
    }
    Timer {
        id: deadline
        interval: 500
        onTriggered: {
            // Keep a stable opaque fallback even if a late reply arrives.
            root.loadForm()
            root.timedOut = true
            root.preparing = false
            root.Window.window.show()
        }
    }

    Image {
        id: background
        objectName: "lockWallpaper"
        anchors.fill: parent
        cache: false
        source: !root.timedOut && root.wallpaper.Type === "image" && root.wallpaper.Path
                ? root.controller.status.wallpaperSource(root.wallpaper.Path,
                    root.wallpaper.Fit, Qt.size(root.width, root.height)) : ""
        asynchronous: true
        onStatusChanged: if (root.preparing) Qt.callLater(root.showWhenReady)
        // Pad and Tile need the original pixel dimensions.
        sourceSize: fillMode === Image.Pad || fillMode === Image.Tile
                    ? Qt.size(-1, -1) : Qt.size(root.width, root.height)
        clip: true
        fillMode: {
            switch (root.wallpaper.Fit) {
            case "contain": return Image.PreserveAspectFit
            case "stretch": return Image.Stretch
            case "center": return Image.Pad
            case "tile": return Image.Tile
            default: return Image.PreserveAspectCrop
            }
        }
    }
    Rectangle {
        objectName: "lockScrim"
        anchors.fill: parent
        color: Theme.dark ? "#66000000" : "#88f6f2ff"
    }
    Loader {
        id: form
        onLoaded: item.forceActiveFocus()
        anchors.fill: parent
        focus: true
        onStatusChanged: {
            if (status === Loader.Error) Qt.exit(1)
        }
    }
}
