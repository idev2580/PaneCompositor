// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import QtQuick.Controls
import QtQuick.Layouts

// Draggable monitor layout. Click selects, drag moves, release applies the
// new position through the daemon.
GroupBox {
    id: root

    required property var displayClient

    title: qsTr("Layout")

    property var infos: displayClient.allInfos
    property real margin: 16

    function logicalWidth(info) {
        var w = info.width / info.scale;
        var h = info.height / info.scale;
        return (info.transform % 2 === 1) ? h : w;
    }

    function logicalHeight(info) {
        var w = info.width / info.scale;
        var h = info.height / info.scale;
        return (info.transform % 2 === 1) ? w : h;
    }

    readonly property var bounds: {
        var list = root.infos;
        if (!list || list.length === 0)
            return { x: 0, y: 0, w: 1, h: 1 };
        var x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
        for (var i = 0; i < list.length; i++) {
            var info = list[i];
            x0 = Math.min(x0, info.x);
            y0 = Math.min(y0, info.y);
            x1 = Math.max(x1, info.x + root.logicalWidth(info));
            y1 = Math.max(y1, info.y + root.logicalHeight(info));
        }
        return { x: x0, y: y0, w: Math.max(x1 - x0, 1), h: Math.max(y1 - y0, 1) };
    }

    readonly property real fit: {
        var b = root.bounds;
        return Math.min((stage.width - 2 * root.margin) / b.w, (stage.height - 2 * root.margin) / b.h);
    }

    Label {
        anchors.centerIn: parent
        visible: !root.infos || root.infos.length === 0
        text: qsTr("No outputs connected.")
    }

    Item {
        id: stage

        anchors.fill: parent

        Repeater {
            model: root.infos

            delegate: Rectangle {
                id: screen

                required property var modelData
                property var info: modelData
                objectName: "monitor-" + info.name

                readonly property real layoutX: root.margin + (info.x - root.bounds.x) * root.fit
                readonly property real layoutY: root.margin + (info.y - root.bounds.y) * root.fit
                x: layoutX
                y: layoutY
                width: Math.max(root.logicalWidth(info) * root.fit, 48)
                height: Math.max(root.logicalHeight(info) * root.fit, 32)
                radius: Theme.controlRadius
                color: info.enabled ? palette.highlight : palette.window
                border.width: displayClient.selectedOutput === info.name ? 3 : 1
                // The selected outline uses the text colour, which shows on
                // the main colour (enabled) and on the background (disabled)
                // in both the dark and the light scheme.
                border.color: displayClient.selectedOutput === info.name ? Theme.text : palette.mid

                function applyPosition() {
                    var lx = Math.round((screen.x - root.margin) / root.fit + root.bounds.x);
                    var ly = Math.round((screen.y - root.margin) / root.fit + root.bounds.y);
                    if (lx !== info.x || ly !== info.y)
                        displayClient.applyOutput(info.name, { "x": lx, "y": ly });
                    else
                        displayClient.refresh();
                }

                Label {
                    anchors.centerIn: parent
                    horizontalAlignment: Text.AlignHCenter
                    color: info.enabled ? palette.highlightedText : palette.text
                    text: (info.primary ? "★ " : "") + info.name + "\n" + info.width + "×" + info.height
                }

                ClickArea {
                    id: input
                    anchors.fill: parent
                    onClicked: button => {
                        if (button === Qt.LeftButton)
                            displayClient.selectOutput(screen.info.name)
                    }
                }
                DragHandler {
                    // Once the shared hold fires, the passive handler must
                    // not take over the remainder of that contact.
                    enabled: !input.holdCommitted
                    target: screen
                    onGrabChanged: (transition, point) => {
                        if (transition === PointerDevice.UngrabExclusive && !input.holdCommitted)
                            screen.applyPosition()
                        else if (transition === PointerDevice.CancelGrabExclusive) {
                            screen.x = Qt.binding(() => screen.layoutX)
                            screen.y = Qt.binding(() => screen.layoutY)
                            root.displayClient.refresh()
                        }
                    }
                }
            }
        }
    }
}
