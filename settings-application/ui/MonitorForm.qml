// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Per-monitor controls for the selected output. Every change applies
// immediately through the daemon.
ScrollView {
    id: root

    required property var displayClient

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

    Kirigami.FormLayout {
        width: root.availableWidth

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Monitor")
        }
        ComboBox {
            Kirigami.FormData.label: qsTr("Output:")
            Layout.fillWidth: true
            enabled: root.hasSelection
            model: displayClient.outputs
            currentIndex: displayClient.outputs.indexOf(displayClient.selectedOutput)
            onActivated: displayClient.selectOutput(textAt(index))
        }
        Label {
            Layout.fillWidth: true
            visible: root.hasSelection
            text: root.info.description ? root.info.description : ""
            wrapMode: Text.Wrap
            font.italic: true
        }
        Switch {
            Kirigami.FormData.label: qsTr("Enabled:")
            enabled: root.hasSelection
            checked: !!root.info.enabled
            onClicked: displayClient.applyConfig({ "enabled": checked })
        }
        Button {
            enabled: root.hasSelection && !root.info.primary
            text: root.info.primary ? qsTr("★ Primary Display") : qsTr("Set as Primary")
            onClicked: displayClient.setPrimary(displayClient.selectedOutput)
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
        }
        ComboBox {
            Kirigami.FormData.label: qsTr("Resolution:")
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
        ComboBox {
            Kirigami.FormData.label: qsTr("Refresh Rate:")
            Layout.fillWidth: true
            enabled: root.hasSelection && root.refreshRates.length > 0
            model: root.refreshRates.map(function (r) { return refreshLabel(r); })
            currentIndex: Math.max(root.refreshRates.indexOf(root.info.refresh), 0)
            onActivated: {
                displayClient.applyConfig({ "width": root.info.width, "height": root.info.height, "refresh": root.refreshRates[index] });
            }
        }
        ComboBox {
            Kirigami.FormData.label: qsTr("Orientation:")
            Layout.fillWidth: true
            enabled: root.hasSelection
            model: root.orientations
            currentIndex: Math.min(Math.max(root.info.transform || 0, 0), 7)
            onActivated: displayClient.applyConfig({ "transform": index })
        }
        SpinBox {
            objectName: "scaleSpinBox"
            Kirigami.FormData.label: qsTr("Scale:")
            Layout.fillWidth: true
            enabled: root.hasSelection
            from: 50
            to: 400
            stepSize: 5
            editable: true
            value: Math.round((root.info.scale || 1) * 100)
            textFromValue: function (value, locale) { return value + " %"; }
            valueFromText: function (text, locale) {
                var parsed = parseInt(text, 10);
                return isNaN(parsed) ? 100 : parsed;
            }
            onValueModified: displayClient.applyConfig({ "scale": value / 100 })
        }
        Flow {
            objectName: "scalePresetsRow"
            Layout.fillWidth: true
            spacing: 6
            enabled: root.hasSelection
            Repeater {
                model: [100, 125, 150, 175, 200]
                delegate: Button {
                    required property int modelData
                    objectName: "scalePreset-" + modelData
                    text: modelData + "%"
                    checked: Math.round((root.info.scale || 1) * 100) === modelData
                    onClicked: displayClient.applyConfig({ "scale": modelData / 100 })
                }
            }
        }
        RowLayout {
            visible: root.hasSelection && (root.info.dpi || 0) > 0
            Layout.fillWidth: true
            spacing: 8
            Label {
                objectName: "recommendedScaleLabel"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.italic: true
                text: qsTr("Recommended: %1% (%2 DPI)")
                    .arg(Math.round((root.info.recommended_scale || 1) * 100))
                    .arg(Math.round(root.info.dpi || 0))
            }
            Button {
                objectName: "applyRecommendedScaleButton"
                visible: Math.round((root.info.scale || 1) * 100) !== Math.round((root.info.recommended_scale || 1) * 100)
                text: qsTr("Use Recommended")
                onClicked: displayClient.applyConfig({ "scale": root.info.recommended_scale || 1 })
            }
        }
        RowLayout {
            Kirigami.FormData.label: qsTr("Position:")
            Layout.fillWidth: true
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

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
        }
        Switch {
            Kirigami.FormData.label: qsTr("Auto-rotate:")
            enabled: root.hasSelection
            checked: !!root.info.auto_rotate
            onClicked: displayClient.applyConfig({ "auto_rotate": checked })
        }
        ComboBox {
            Kirigami.FormData.label: qsTr("Auto-rotate Offset:")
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

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
        }
        ComboBox {
            id: touchCombo

            objectName: "touchCombo"
            Kirigami.FormData.label: qsTr("Touchscreen:")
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

        // Applies to every monitor, not only the selected one.
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("HiDPI & X11 Apps")
        }
        Switch {
            objectName: "autoHiDpiSwitch"
            Kirigami.FormData.label: qsTr("Automatic HiDPI scaling:")
            enabled: displayClient.available
            checked: displayClient.autoHiDpi !== false
            onClicked: displayClient.setAutoHiDpi(checked)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("Automatically picks a scale factor from each monitor's physical DPI when connected without a custom scale.")
        }
        ComboBox {
            objectName: "xwaylandScaleCombo"
            Kirigami.FormData.label: qsTr("Enlarge X11 apps:")
            Layout.fillWidth: true
            enabled: displayClient.available
            model: [qsTr("Don't enlarge"), qsTr("Enlarge")]
            currentIndex: displayClient.xwaylandScaleApps ? 1 : 0
            onActivated: displayClient.setXwaylandScaleApps(index === 1)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.italic: true
            text: displayClient.xwaylandScaleApps
                ? qsTr("X11 apps are stretched by the monitor scale: same size as other apps, but blurry.")
                : qsTr("X11 apps render at native resolution with Xft.dpi updated: HiDPI-aware X11 apps stay sharp.")
        }
    }
}
