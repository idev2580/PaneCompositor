import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Per-monitor controls for the selected output. Every change applies
// immediately through the daemon.
GroupBox {
    id: root

    required property var displayClient

    title: qsTr("Monitor")

    property var info: displayClient.outputInfo
    property var modes: displayClient.modes
    property bool hasSelection: displayClient.selectedOutput !== ""

    readonly property var resolutions: {
        var seen = ({});
        var list = [];
        for (var i = 0; i < root.modes.length; i++) {
            var m = root.modes[i];
            var key = m.width + "x" + m.height;
            if (!seen[key]) {
                seen[key] = true;
                list.push({ "label": key, "width": m.width, "height": m.height });
            }
        }
        return list;
    }

    readonly property var refreshRates: {
        var list = [];
        var seen = ({});
        for (var i = 0; i < root.modes.length; i++) {
            var m = root.modes[i];
            if (m.width === root.info.width && m.height === root.info.height && !seen[m.refresh]) {
                seen[m.refresh] = true;
                list.push(m.refresh);
            }
        }
        list.sort(function (a, b) { return b - a; });
        return list;
    }

    readonly property var orientations: ["Normal", "90°", "180°", "270°", "Flipped", "Flipped + 90°", "Flipped + 180°", "Flipped + 270°"]

    // Same-named touchscreens are indistinguishable by name alone; the
    // trailing ID keeps each row pickable so the wrong screen cannot be
    // chosen by accident.
    readonly property var touchRows: {
        var devices = displayClient.touchDevices
        var counts = ({})
        for (var i = 0; i < devices.length; i++)
            counts[devices[i].name] = (counts[devices[i].name] || 0) + 1
        var rows = [{ "name": qsTr("Automatic"), "id": "" }]
        for (var j = 0; j < devices.length; j++) {
            var label = devices[j].name
            if (counts[devices[j].name] > 1)
                label += " [" + devices[j].id.slice(-8) + "]"
            rows.push({ "name": label, "id": devices[j].id })
        }
        return rows
    }

    function refreshLabel(mhz) {
        if (mhz <= 0)
            return qsTr("Default");
        var hz = mhz / 1000;
        return (Number.isInteger(hz) ? hz.toString() : hz.toFixed(2)) + qsTr(" Hz");
    }

    function applyPosition() {
        displayClient.applyConfig({ "x": xSpin.value, "y": ySpin.value });
    }

    ScrollView {
        anchors.fill: parent

        ColumnLayout {
            width: root.width - 24
            spacing: 10

            Label {
                text: qsTr("Output")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                enabled: root.hasSelection
                model: displayClient.outputs
                currentIndex: displayClient.outputs.indexOf(displayClient.selectedOutput)
                onActivated: displayClient.selectOutput(textAt(index))
            }

            Label {
                visible: root.hasSelection
                text: root.info.description ? root.info.description : ""
                wrapMode: Text.Wrap
                font.italic: true
            }

            RowLayout {
                enabled: root.hasSelection
                Label {
                    text: qsTr("Enabled")
                    Layout.fillWidth: true
                }
                Switch {
                    checked: !!root.info.enabled
                    onClicked: displayClient.applyConfig({ "enabled": checked })
                }
            }

            Button {
                Layout.fillWidth: true
                enabled: root.hasSelection && !root.info.primary
                text: root.info.primary ? qsTr("★ Primary Display") : qsTr("Set as Primary")
                onClicked: displayClient.setPrimary(displayClient.selectedOutput)
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Resolution")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                enabled: root.hasSelection
                model: root.resolutions.map(function (r) { return r.label; })
                currentIndex: {
                    var current = root.info.width + "x" + root.info.height;
                    return Math.max(model.indexOf(current), 0);
                }
                onActivated: {
                    var pick = root.resolutions[index];
                    var keep = root.info.refresh;
                    if (root.refreshRates.indexOf(keep) < 0)
                        keep = 0;
                    displayClient.applyConfig({ "width": pick.width, "height": pick.height, "refresh": keep });
                }
            }

            Label {
                text: qsTr("Refresh Rate")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                enabled: root.hasSelection && root.refreshRates.length > 0
                model: root.refreshRates.map(function (r) { return refreshLabel(r); })
                currentIndex: Math.max(root.refreshRates.indexOf(root.info.refresh), 0)
                onActivated: {
                    displayClient.applyConfig({ "width": root.info.width, "height": root.info.height, "refresh": root.refreshRates[index] });
                }
            }

            Label {
                text: qsTr("Orientation")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                enabled: root.hasSelection
                model: root.orientations
                currentIndex: Math.min(Math.max(root.info.transform || 0, 0), 7)
                onActivated: displayClient.applyConfig({ "transform": index })
            }

            Label {
                text: qsTr("Scale")
                font.bold: true
            }
            SpinBox {
                Layout.fillWidth: true
                enabled: root.hasSelection
                from: 50
                to: 400
                stepSize: 25
                value: Math.round((root.info.scale || 1) * 100)
                textFromValue: function (value, locale) { return value + " %"; }
                valueFromText: function (text, locale) { return parseInt(text, 10); }
                onValueModified: displayClient.applyConfig({ "scale": value / 100 })
            }

            Label {
                text: qsTr("Position")
                font.bold: true
            }
            RowLayout {
                enabled: root.hasSelection
                Label {
                    text: qsTr("X")
                }
                SpinBox {
                    id: xSpin

                    Layout.fillWidth: true
                    from: -10000
                    to: 10000
                    editable: true
                    value: root.info.x || 0
                    onValueModified: root.applyPosition()
                }
                Label {
                    text: qsTr("Y")
                }
                SpinBox {
                    id: ySpin

                    Layout.fillWidth: true
                    from: -10000
                    to: 10000
                    editable: true
                    value: root.info.y || 0
                    onValueModified: root.applyPosition()
                }
            }

            RowLayout {
                enabled: root.hasSelection
                Label {
                    text: qsTr("Auto-rotate")
                    Layout.fillWidth: true
                }
                Switch {
                    checked: !!root.info.auto_rotate
                    onClicked: displayClient.applyConfig({ "auto_rotate": checked })
                }
            }

            Label {
                text: qsTr("Auto-rotate Offset")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                enabled: root.hasSelection
                model: ["+0°", "+90°", "+180°", "+270°"]
                currentIndex: Math.min(Math.max(Math.round((root.info.rotation_offset || 0) / 90), 0), 3)
                onActivated: displayClient.applyConfig({ "rotation_offset": index * 90 })
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.italic: true
                text: qsTr("Auto-rotate needs an orientation sensor.")
            }

            Label {
                text: qsTr("Touchscreen")
                font.bold: true
            }
            ComboBox {
                id: touchCombo

                objectName: "touchCombo"
                Layout.fillWidth: true
                enabled: root.hasSelection && displayClient.touchDevices.length > 0
                model: root.touchRows
                textRole: "name"
                valueRole: "id"
                currentIndex: {
                    var manual = root.info.touch || [];
                    var pick = manual.length === 0 ? "" : manual[0];
                    return Math.max(indexOfValue(pick), 0);
                }
                onActivated: {
                    var value = valueAt(index);
                    if (value === "")
                        displayClient.setOutputTouch(displayClient.selectedOutput, []);
                    else
                        displayClient.setOutputTouch(displayClient.selectedOutput, [value]);
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.italic: true
                text: {
                    var effective = root.info.touch_effective || [];
                    if (displayClient.touchDevices.length === 0)
                        return qsTr("No touchscreens detected.");
                    if (effective.length === 0)
                        return qsTr("This screen has no touchscreen assigned.");
                    var names = [];
                    for (var i = 0; i < effective.length; i++) {
                        var at = touchCombo.indexOfValue(effective[i]);
                        names.push(at >= 0 ? touchCombo.model[at].name : effective[i]);
                    }
                    return qsTr("Using: %1").arg(names.join(", "));
                }
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }
}
