// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Global shell chrome policy. Every change applies immediately through
// the daemon and the shell picks it up live.
Kirigami.ScrollablePage {
    id: root

    required property var shellClient
    // Set by Main.qml: true while this page replaces the list (narrow window).
    property bool showBack: false
    readonly property string wallpaperType: root.shellClient.wallpaperType || "color"
    readonly property string wallpaperPath: root.shellClient.wallpaperPath || ""
    readonly property url wallpaperSource: root.shellClient.wallpaperSource || ""
    readonly property string wallpaperColor: root.shellClient.wallpaperColor || "#17122b"
    readonly property string wallpaperFit: root.shellClient.wallpaperFit || "cover"

    signal backClicked

    title: qsTr("Shell")
    titleDelegate: DetailTitle {
        text: root.title
        showBack: root.showBack
        onBackRequested: root.backClicked()
    }

    component TransparencySlider: RowLayout {
        id: row
        required property string panel
        enabled: root.shellClient.available
        Slider {
            id: slider
            objectName: row.panel + "TransparencySlider"
            from: 0
            to: 100
            stepSize: 1
            live: false
            value: root.shellClient.transparency?.[row.panel] ?? 12
            onMoved: if (!pressed) root.shellClient.setTransparency(row.panel, Math.round(value))
            onPressedChanged: if (!pressed) root.shellClient.setTransparency(row.panel, Math.round(value))
        }
        Label { text: Math.round(slider.position * 100) + "%" }
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Background transparency")
        }
        TransparencySlider {
            panel: "launcher"
            Kirigami.FormData.label: qsTr("Launcher:")
        }
        TransparencySlider {
            panel: "controls"
            Kirigami.FormData.label: qsTr("Quick Controls:")
        }
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Top Bar")
        }
        ShellComboBox {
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
        ShellComboBox {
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
        ShellComboBox {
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
        ShellComboBox {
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
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Wallpaper")
        }
        Rectangle {
            objectName: "wallpaperPreview"
            Kirigami.FormData.label: qsTr("Preview:")
            implicitWidth: 240
            implicitHeight: 135
            radius: Theme.controlRadius
            clip: true
            color: root.wallpaperColor
            border.color: Theme.border
            border.width: 1

            Image {
                anchors.fill: parent
                anchors.margins: 1
                visible: root.wallpaperType === "image" && root.wallpaperSource.toString() !== ""
                source: visible ? root.wallpaperSource : ""
                asynchronous: true
                smooth: true
                clip: true
                fillMode: {
                    switch (root.wallpaperFit) {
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
        ShellComboBox {
            objectName: "wallpaperTypeCombo"
            Kirigami.FormData.label: qsTr("Type:")
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "color", text: qsTr("Solid color") },
                { value: "image", text: qsTr("Image") }
            ]
            currentValue: root.wallpaperType
            onActivated: root.shellClient.setWallpaperType(currentValue)
        }
        RowLayout {
            Kirigami.FormData.label: qsTr("Image:")
            visible: root.wallpaperType === "image"
            spacing: 8

            TextField {
                background: ShellFieldBackground {}
                objectName: "wallpaperPathField"
                Layout.fillWidth: true
                readOnly: true
                placeholderText: qsTr("No image selected")
                text: root.wallpaperPath
                selectionColor: Theme.accent
                selectedTextColor: Theme.textOnAccent
            }
            ShellButton {
                objectName: "wallpaperBrowseButton"
                enabled: root.shellClient.available
                text: qsTr("Browse…")
                onClicked: wallpaperFileDialog.open()
            }
            ShellButton {
                objectName: "wallpaperClearButton"
                enabled: root.shellClient.available && root.wallpaperPath !== ""
                text: qsTr("Clear")
                onClicked: root.shellClient.setWallpaperPath("")
            }
        }
        ShellComboBox {
            objectName: "wallpaperFitCombo"
            Kirigami.FormData.label: qsTr("Positioning:")
            visible: root.wallpaperType === "image"
            enabled: root.shellClient.available
            textRole: "text"
            valueRole: "value"
            model: [
                { value: "cover", text: qsTr("Scaled and cropped") },
                { value: "contain", text: qsTr("Scaled, keep proportions") },
                { value: "stretch", text: qsTr("Stretched") },
                { value: "center", text: qsTr("Centered") },
                { value: "tile", text: qsTr("Tiled") }
            ]
            currentValue: root.wallpaperFit
            onActivated: root.shellClient.setWallpaperFit(currentValue)
        }
        RowLayout {
            Kirigami.FormData.label: qsTr("Background color:")
            spacing: 8

            Rectangle {
                implicitWidth: 28
                implicitHeight: 28
                radius: Theme.controlRadius
                color: root.wallpaperColor
                border.color: Theme.border
                border.width: 1
            }
            Label {
                text: root.wallpaperColor
            }
            ShellButton {
                objectName: "wallpaperColorButton"
                enabled: root.shellClient.available
                text: qsTr("Choose Color…")
                onClicked: {
                    wallpaperColorDialog.selectedColor = root.wallpaperColor
                    wallpaperColorDialog.open()
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: !root.shellClient.available
            text: qsTr("Settings daemon unavailable.")
        }
    }

    FileDialog {
        id: wallpaperFileDialog
        objectName: "wallpaperFileDialog"
        title: qsTr("Choose Wallpaper Image")
        currentFolder: StandardPaths.standardLocations(StandardPaths.PicturesLocation)[0]
        nameFilters: [
            qsTr("Image files (*.png *.jpg *.jpeg *.webp *.bmp *.svg)"),
            qsTr("All files (*)")
        ]
        onAccepted: root.shellClient.setWallpaperUrl(selectedFile)
    }

    ColorDialog {
        id: wallpaperColorDialog
        objectName: "wallpaperColorDialog"
        title: qsTr("Choose Background Color")
        onAccepted: root.shellClient.setWallpaperColor(selectedColor.toString())
    }
}
