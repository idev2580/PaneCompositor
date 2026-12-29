// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// Expected client writes are independent of clicked/activated. Comparing the
// whole list also detects a second call or a neighbouring control firing.
function observe(data) {
    actions = []
    const services = [fakeBluetooth, fakeNetwork, fakeAudio, fakeApps]
    const starts = services.map(service => service.calls.length)
    const refresh = fakeClient.refreshCount
    return function(expected, reads) {
        const writes = []
        services.forEach((service, index) => {
            for (const call of service.calls.slice(starts[index])) {
                if (call.startsWith("Get") && !(reads && call.startsWith(reads))) continue
                if (["StartDiscovery", "StopDiscovery"].includes(call)) continue
                writes.push(call)
            }
        })
        compare(actions.concat(writes), expected, data.tag + " client calls")
        if (data.key === "retryAction") compare(fakeClient.refreshCount, refresh + (reads === "retry" ? 1 : 0))
    }
}

function output(config) {
    return ["output", "HDMI-A-1", config]
}

const fields = {
    connectionMetered: "metered", connectionSecurity: "security", connectionMac: "macAddress",
    connectionPasswordStorage: "passwordStorage", connectionPhase2: "phase2",
    connectionEapMethod: "eapMethod", ipv4Method: "ipv4Method", ipv6Method: "ipv6Method",
    connectionAutoconnect: "autoconnect", connectionPriority: "priority",
    connectionAllUsers: "allUsers", connectionHidden: "hidden",
    ipv4IgnoreAutoDns: "ipv4IgnoreAutoDns", ipv6IgnoreAutoDns: "ipv6IgnoreAutoDns"
}

function editor() {
    return findChild(detailPage(), "connectionEditorLoader").item
}

function formChange(key, value) {
    const form = editor()
    const expected = Object.assign({}, form.form, {[fields[key]]: value})
    let count = 0
    function changed() { ++count }
    form.formChanged.connect(changed)
    return () => {
        form.formChanged.disconnect(changed)
        compare(count, 1, key)
        compare(form.form, expected, key)
    }
}

function choice(data, combo, i) {
    const key = data.key
    const value = combo.valueAt(i)
    const calls = observe(data)
    let expected = [], read, state
    if (fields[key]) state = formChange(key, value)
    else if (key === "outputCombo") expected = [["select", fakeClient.outputs[i]]]
    else if (key === "resolutionCombo" || key === "refreshCombo") {
        const mode = fakeClient.modes[i]
        expected = [output({width: mode.width, height: mode.height, refresh: mode.refresh})]
    } else if (key === "orientationCombo") expected = [output({transform: i})]
    else if (key === "rotationOffsetCombo") expected = [output({rotation_offset: i * 90})]
    else if (key === "touchCombo") expected = [["touch", "HDMI-A-1", i ? ["panel"] : []]]
    else if (key === "xwaylandScaleCombo") expected = [["xwayland", i === 1]]
    else if (key === "powerProfileCombo") expected = [["profile", i]]
    else if (key === "remapFromCombo" || key === "remapToCombo")
        state = () => compare(combo.currentValue, value, data.tag)
    else if (key === "mimeTypePicker") {
        read = "GetDefaults"
        expected = ["GetDefaults:" + JSON.stringify([value])]
        state = () => compare(detailPage().selectedType, value)
    } else if (key.startsWith("app-") || key.startsWith("single-")) {
        const types = key.startsWith("single-") ? ["text/plain"]
            : detailPage().groups.find(group => group.types[0] === key.slice(4)).types
        expected = ["SetDefault:" + JSON.stringify(types) + ":" + combo.model[i].id]
    } else {
        verify(key.endsWith("Combo"), key)
        expected = [[key.slice(0, -5), value]]
    }
    return () => {
        calls(expected, read)
        if (state) state()
    }
}

function button(data, item, combo) {
    const calls = observe(data)
    const page = data.page === "unavailable" ? null : detailPage()
    const key = data.key
    const delta = data.direction === "up" ? 1 : -1
    const address = "00:11:22:33:44:55"
    const client = {
        outputEnabled: output({enabled: false}), makePrimary: ["primary", "HDMI-A-1"],
        scaleSpinBox: output({scale: 1 + delta * 0.05}),
        xSpin: output({x: 1920 + delta, y: 0}), ySpin: output({x: 1920, y: delta}),
        autoRotateSwitch: output({auto_rotate: true}), autoHiDpiSwitch: ["autoHiDpi", false],
        applyRecommendedScaleButton: output({scale: 1.5}),
        tapToClickSwitch: ["tapToClick", false], touchpadNaturalScrollSwitch: ["touchpadNaturalScroll", true],
        mouseNaturalScrollSwitch: ["mouseNaturalScroll", true],
        addKeyRemapButton: ["addRemap", "RALT", "Hangul"], "removeKeyRemap-RALT": ["removeRemap", "RALT"],
        wallpaperClearButton: ["wallpaperPath", ""], showBatteryPercentageSwitch: ["battery", false],
        lockAfterScreenOffSwitch: ["lockAfter", false], lockDelaySpin: ["delay", 5 + delta],
        pinDialogOk: data.group === "remove" ? ["removePin", "test"] : ["setPin", "test", "1234"],
        "addKey-session.quit": ["capture"], "cancelCapture-session.quit": ["cancelCapture"],
        "resetKeys-session.quit": ["reset", "session.quit"],
        confirmMove: ["shortcuts", {"session.quit": ["Alt+Escape", "Alt+F1"], "window.focus_next": []}],
        bluetoothPower: "SetPowered:false", bluetoothDiscoverable: "SetDiscoverable:true",
        bluetoothAdapterRename: "SetAdapterName:Laptop", deviceRename: "SetDeviceName:" + address + ":Keyboard",
        deviceTrusted: "SetTrusted:" + address + ":false", deviceBlocked: "SetBlocked:" + address + ":true",
        deviceForget: "Forget:" + address, networkWifiSwitch: "SetWifiEnabled:false",
        networkRescan: "RequestScan", forgetConfirm: "ForgetConnection:u-home",
        refreshApplications: "GetApplications"
    }
    let expected = [], read, state
    if (data.disabled) state = () => verify(!item.enabled)
    else if (combo) state = () => tryCompare(combo, "opened", true)
    else if (fields[key]) state = formChange(key, data.direction ? delta : key !== "connectionAutoconnect")
    else if (key in client) {
        expected = [client[key]]
        if (key === "refreshApplications") read = "GetApplications"
        if (key === "lockDelaySpin") state = () => tryCompare(fakeLockClient, "lockDelay", 5 + delta)
        if (key === "deviceForget") state = () => compare(page.openAddress, "")
        if (key === "addKey-session.quit") state = () => compare(page.captureTarget, "session.quit")
        if (key === "forgetConfirm") state = () => verify(!page.editing)
    } else if (key === "retryAction") read = "retry"
    else if (key.startsWith("categoryRow-")) {
        if (key === "categoryRow-network") expected = ["RequestScan"]
        state = () => compare(appWin.currentCategory, key.slice(12))
    } else if (key === "backButton")
        state = data.state.editing ? () => verify(!page.editing) : () => tryVerify(listShown)
    else if (key.startsWith("scalePreset-")) expected = [output({scale: Number(key.slice(12)) / 100})]
    else if (key.startsWith("monitor-")) expected = [["select", key.slice(8)]]
    else if (key.endsWith("PinButton")) state = () => {
        const dialog = findChild(page, "pinDialog")
        tryCompare(dialog, "opened", true)
        compare(dialog.action, key.split("Pin")[0])
    }
    else if (key === "wallpaperBrowseButton" || key === "wallpaperColorButton")
        state = () => tryCompare(findChild(page, key === "wallpaperBrowseButton"
                                          ? "wallpaperFileDialog" : "wallpaperColorDialog"), "visible", true)
    else if (key === "dismissShortcutMessage") state = () => compare(page.message, "")
    else if (key.startsWith("remove-keyChip-"))
        expected = [["shortcuts", {[key.split("-")[2]]: []}]]
    else if (key === "deviceConnect")
        expected = [(data.state["device.connected"] ? "Disconnect"
                     : data.state["device.paired"] ? "Connect" : "Pair") + ":" + address]
    else if (key === "deviceButton" || key === "deviceMore")
        state = () => compare(page.openAddress, data.group ? data.group.slice(7) : address)
    else if (key === "soundMute" || key === "soundDefault") {
        const name = data.group.slice(6), input = name === "source1"
        if (key === "soundMute") expected = [input ? "SetInputMuted:source1:false" : "SetMuted:" + name + ":true"]
        else if (name === "sink2") expected = ["SetDefaultDevice:sink2"]
        else state = () => verify(item.checked)
    } else if (key === "connectionToggle")
        expected = [(data.state["savedRow.row.state"] === "connected" ? "Deactivate" : "Activate") + "Connection:u-home"]
    else if (key === "connectionEdit" || key.startsWith("connection-u-"))
        state = () => compare(page.editUuid, key === "connection-u-wired" ? "u-wired" : "u-home")
    else if (key === "newNetworkAdd" || key === "newNetwork-Corp" || key === "addHiddenNetwork")
        state = () => compare(page.newNetwork.ssid, key === "addHiddenNetwork" ? "" : "Corp")
    else if (key === "connectionPasswordReveal") state = () => {
        compare(item.checked, !data.state.checked)
        compare(findChild(page, "connectionPassword").echoMode, data.state.checked ? TextInput.Password : TextInput.Normal)
    }
    else if (key === "connectionForget") state = () => tryCompare(findChild(page, "forgetDialog"), "opened", true)
    else if (key === "connectionCancel") state = () => verify(!page.editing)
    else if (key === "connectionSave") {
        const method = data.group === "enterprise" ? "AddWifiConnection:" : "UpdateConnection:u-home:"
        expected = [method + JSON.stringify(editor().form)]
    } else if (key === "cancelMove") state = () => compare(page.pendingChanges, null)
    else if (key === "forgetCancel") state = () => verify(page.editing)
    else if (key === "pinDialogCancel") state = () => compare(fakeLockClient.pinSet, data.group !== "set")
    else fail("Missing effect: " + key)
    const dialogName = key.startsWith("pinDialog") ? "pinDialog"
        : key.endsWith("Move") ? "confirmDialog" : key.startsWith("forget") ? "forgetDialog" : ""
    const dialog = dialogName ? findChild(page, dialogName) : null
    if (dialogName) verify(dialog.opened)
    if (data.narrowDialog) {
        compare(appWin.width, 320)
        compare(appWin.height, 480)
        verify(dialog.width <= appWin.width && dialog.height <= appWin.height)
        const rect = Buttons.bounds(item)
        verify(rect[0] >= 0 && rect[1] >= 0 && rect[2] <= 320 && rect[3] <= 480, data.tag)
        Buttons.eachItem(dialog.contentItem, child => {
            verify(!(child.bodyChanged && child.dismissed), "Unexpected modal HintSlot")
        })
    }
    return function(activated) {
        if (activated && state) state()
        if (dialogName) tryVerify(() => activated ? !dialog || !dialog.visible : dialog && dialog.opened)
        calls(activated ? expected : [], activated ? read : undefined)
    }
}
