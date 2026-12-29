// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// Imported in the navigation fixture's scope. Use the real Main window and
// delegates, including the style-provided SpinBox indicators and popup ListView.

function rows() {
    const result = []
    function add(page, names, group) {
        for (const name of names.split(" ")) {
            const [key, direction] = name.split(".")
            const tag = [page, group, name].filter(Boolean).join("/")
            result.push({tag, page, group, key: direction === "up" || direction === "down" ? key : name,
                         direction: direction === "up" || direction === "down" ? direction : "", text: null})
        }
    }
    for (const category of ["display", "inputs", "sound", "brightness", "network", "bluetooth",
                            "shell", "shortcuts", "default-apps", "lock", "power"])
        add("sidebar", "categoryRow-" + category)
    add("unavailable", "retryAction")
    add("display", "monitor-HDMI-A-1 monitor-eDP-1 outputCombo outputEnabled makePrimary resolutionCombo refreshCombo orientationCombo scaleSpinBox.up scaleSpinBox.down xSpin.up xSpin.down ySpin.up ySpin.down autoRotateSwitch rotationOffsetCombo touchCombo autoHiDpiSwitch xwaylandScaleCombo applyRecommendedScaleButton")
    for (const scale of [100, 125, 150, 175, 200]) add("display", "scalePreset-" + scale)
    add("display", "monitor-HDMI-A-1 monitor-eDP-1 resolutionCombo outputCombo", "narrow")
    add("inputs", "tapToClickSwitch touchpadNaturalScrollSwitch mouseNaturalScrollSwitch virtualKeyboardCombo remapFromCombo remapToCombo addKeyRemapButton")
    add("shell", "barPositionCombo barMonitorsCombo colorSchemeCombo mainColorCombo wallpaperTypeCombo wallpaperBrowseButton wallpaperClearButton wallpaperFitCombo wallpaperColorButton")
    add("power", "powerProfileCombo powerButtonCombo lidCloseCombo screenOffTimeoutCombo autoSuspendTimeoutCombo showBatteryPercentageSwitch")
    add("default-apps", "refreshApplications mimeTypePicker single-text/plain app-text/plain app-x-scheme-handler/http app-x-scheme-handler/mailto app-inode/directory app-application/pdf app-image/png app-audio/mpeg app-video/mp4")
    add("shortcuts", "confirmMove cancelMove dismissShortcutMessage remove-keyChip-launcher.toggle-Super remove-keyChip-window.focus_next-Alt+F1 remove-keyChip-session.quit-Alt+Escape")
    add("network", "networkWifiSwitch connection-u-home connection-u-wired newNetwork-Corp addHiddenNetwork")
    add("network", "connectionAutoconnect connectionPriority.up connectionPriority.down connectionAllUsers connectionMetered connectionHidden connectionMac connectionSecurity connectionPasswordStorage ipv4Method ipv6Method ipv4IgnoreAutoDns ipv6IgnoreAutoDns connectionForget connectionCancel connectionSave forgetConfirm forgetCancel", "editor")
    add("network", "connectionEapMethod connectionPhase2 connectionSave", "enterprise")
    add("bluetooth", "bluetoothPower bluetoothDiscoverable deviceTrusted deviceBlocked deviceForget")
    for (const address of ["AA", "BB"]) add("bluetooth", "deviceButton", "device-" + address)
    for (const name of ["sink1", "sink2", "source1"]) add("sound", "soundDefault soundMute", "sound-" + name)
    add("lock", "setPinButton changePinButton removePinButton lockAfterScreenOffSwitch lockDelaySpin.up lockDelaySpin.down")
    for (const action of ["set", "change", "remove"]) add("lock", "pinDialogOk pinDialogCancel", action)

    const sources = hoverExpectations.targets.filter(t => t.source.startsWith("settings-application/"))
    compare(sources.length, 14)
    for (const target of sources) {
        for (const state of target.cases) {
            const type = state.when.page || target.source.split("/").pop().split(".")[0]
            const page = type === "DefaultApplicationsDetail" ? "default-apps"
                : type === "ConnectionEditor" ? "network" : type.replace("Detail", "").toLowerCase()
            const key = ({"savedRow.edit": "connectionEdit", "newRow.add": "newNetworkAdd"})[target.key]
                || target.key.replace("{from}", state.when.from).replace("{id}", state.when.id)
            result.push({tag: state.id, page, key, text: state.text, state: state.when,
                         disabled: state.enabled === false, from: state.from})
        }
    }
    return result
}

function prepare(data) {
    const state = data.state || {}
    const key = data.key
    if (data.page === "sidebar") return control(key, sidebar())
    if (data.page === "unavailable") {
        fakeClient.available = false
        return control(key, sidebar())
    }
    if (state.showBack || data.narrowDialog || data.group === "narrow") {
        appWin.width = data.group === "narrow" ? 560 : 320
        appWin.height = data.group === "narrow" ? 720 : 480
        tryCompare(appWin, "isNarrow", true)
    }
    fakeClient.touchDevices = [{name: "Screen", id: "panel"}]
    fakeClient.outputInfo = Object.assign({}, fakeClient.allInfos[0], {dpi: 144, recommended_scale: 1.5})
    fakeLockClient.pinSet = key === "changePinButton" || key === "removePinButton"
        || data.group === "change" || data.group === "remove"
    fakeLockClient.lockDelay = 5
    fakeInputClient.keyRemaps = {RALT: "Hangul"}
    fakeInputClient.available = state["inputClient.available"] !== false
    fakeShellClient.wallpaperType = "image"
    fakeShellClient.wallpaperPath = "sample.png"
    appWin.selectCategory(data.page)
    const page = detailPage()
    tryVerify(() => page.visible && !appWin.pageStack.columnView.moving)
    if (state.showBack) return findBack()
    let root = page
    if (data.page === "display") {
        const canvas = key.startsWith("monitor-")
        compare(page.stacked, data.group === "narrow")
        root = findChild(page, page.stacked ? (canvas ? "narrowMonitorCanvas" : "narrowMonitorForm")
                                          : (canvas ? "monitorCanvas" : "monitorForm"))
        verify(root.visible)
    } else if (data.page === "default-apps") {
        tryCompare(page, "busy", false)
        const apps = page.apps.slice()
        apps.push({id: "all.desktop", name: "All", types: page.groups.reduce((types, group) => types.concat(group.types), [])})
        page.apps = apps
        page.selectedType = "text/plain"
    } else if (data.page === "sound") {
        root = findChild(page, data.group)
    } else if (data.page === "network") {
        if (data.group === "editor" || state.editing || key === "connectionPasswordReveal") page.edit("u-home")
        if (data.group === "enterprise") page.add(page.networkOf("Corp"))
        if (key === "connectionToggle" || key === "connectionEdit") {
            const connection = Object.assign({}, page.connections[0], {state: state["savedRow.row.state"] || "connected"})
            page.connections = [connection]
            page.connectionKeys = [connection.uuid]
        }
        if (key === "connectionPasswordReveal") findChild(page, key).checked = state.checked
        if (key.startsWith("forget")) {
            const dialog = findChild(page, "forgetDialog")
            dialog.open()
            tryCompare(dialog, "opened", true)
            root = dialog.footer
        }
    } else if (data.page === "bluetooth") {
        if (data.group) root = findChild(page, data.group)
        if (key === "bluetoothAdapterRename") {
            page.adapterName = "PC"
            findChild(page, "bluetoothAdapterName").text = "Laptop"
        } else if (key.startsWith("device") && !data.group) {
            const address = "00:11:22:33:44:55"
            page.devices = [Object.assign({}, page.devices[0], {
                address, name: "Keys", paired: state["device.paired"] !== false,
                connected: state["device.connected"] === true
            })]
            page.deviceKeys = [address]
            if (key !== "deviceConnect" && key !== "deviceMore") page.openAddress = address
            if (key === "deviceRename") findChild(page, "deviceName").text = "Keyboard"
        }
    } else if (data.page === "shortcuts") {
        fakeShortcutClient.available = state["shortcutClient.available"] !== false
        if (state.sameKeys === false) fakeShortcutClient.setShortcuts({"session.quit": ["Alt+F4"]})
        if (state["shortcutClient.capturing"]) page.startCapture("session.quit")
        if (key === "dismissShortcutMessage") page.message = "Warning"
        if (key === "confirmMove" || key === "cancelMove") {
            page.startCapture("session.quit")
            fakeShortcutClient.press("Alt+F1")
            const dialog = findChild(page, "confirmDialog")
            tryCompare(dialog, "opened", true)
            root = dialog.footer
        }
    } else if (data.page === "lock" && data.group) {
        const dialog = findChild(page, "pinDialog")
        dialog.openFor(data.group)
        tryCompare(dialog, "opened", true)
        findChild(dialog.contentItem, "pinDialogPassword").text = "test"
        findChild(dialog.contentItem, "pinDialogPin").text = "1234"
        findChild(dialog.contentItem, "pinDialogConfirm").text = "1234"
        root = dialog.footer
    }
    verify(!!root, data.tag)
    const item = control(key, root)
    if (data.direction) return item[data.direction].indicator
    return item
}

function closeDialogs() {
    if (appWin.pageStack.depth < 2) return
    for (const name of ["pinDialog", "confirmDialog", "forgetDialog",
                        "wallpaperColorDialog", "wallpaperFileDialog"]) {
        const dialog = findChild(detailPage(), name)
        if (dialog && dialog.visible) dialog.close()
    }
}

function reveal(item) {
    verify(item && item.visible)
    verify(waitForPolish(appWin))
    appWin.update()
    verify(waitForRendering(item))
    for (let view = item.parent; view; view = view.parent) {
        if (view.contentY === undefined || view.contentHeight <= view.height) continue
        const y = item.mapToItem(view, 0, 0).y
        if (y < 0 || y + item.height > view.height) {
            view.contentY = Math.round(Math.max(view.originY, Math.min(view.originY + view.contentHeight - view.height,
                                      view.contentY + y - (view.height - item.height) / 2)))
        }
    }
    verify(item.width > 0 && item.height > 0, item.objectName)
    appWin.update()
    verify(waitForRendering(item))
}

function eachItem(item, visit) {
    if (!item.visible || item.opacity <= 0) return
    visit(item)
    for (const child of item.children) eachItem(child, visit)
}

function bounds(item) {
    const p = item.mapToItem(null, 0, 0)
    return [p.x, p.y, p.x + item.width, p.y + item.height]
}

function showHint(button, text, point) {
    const slot = findChild(appWin, "settingsHintSlot")
    const before = bounds(button)
    const p = point || position(button, "center")
    mouseMove(button, p[0], p[1])
    tryVerify(() => !!slot.body && slot.body.visible && slot.body.source === button, 1500, text)
    const body = slot.body
    appWin.update()
    verify(waitForRendering(body))
    compare(body.pageText, text)
    compare(body.text, text)
    verify(body.opacity > 0 && body.width > 0 && body.height > 0)
    compare(bounds(button), before)
    const box = bounds(body)
    verify(box[0] >= 0 && box[1] >= 0 && box[2] <= appWin.width && box[3] <= appWin.height)
    verify(settingsFrames.hasText(body), text + " missing glyphs")
    eachItem(appWin.contentItem, item => {
        if (!item.contextRequested && !item.click && !item.valueModified && !item.popup) return
        const rect = bounds(item)
        for (let p = item.parent; p; p = p.parent) {
            if (!p.clip) continue
            const clip = bounds(p)
            for (let i = 0; i < 4; ++i)
                rect[i] = i < 2 ? Math.max(rect[i], clip[i]) : Math.min(rect[i], clip[i])
        }
        verify(Math.min(rect[2], box[2]) <= Math.max(rect[0], box[0])
               || Math.min(rect[3], box[3]) <= Math.max(rect[1], box[1]), item.objectName + " overlaps")
    })
}

function position(item, edge) {
    const x = Math.floor(item.width / 2), y = Math.floor(item.height / 2)
    switch (edge) {
    case "left": return [1, y]
    case "right": return [Math.floor(item.width) - 1, y]
    case "top": return [x, 1]
    case "bottom": return [x, Math.floor(item.height) - 1]
    default: return [x, y]
    }
}

function firstClickRows() {
    const cases = []
    for (const row of rows()) {
        for (const delayed of [true, false]) {
            for (const edge of ["center", "left", "right", "top", "bottom"]) {
                cases.push(Object.assign({}, row, {
                    tag: row.tag + "-" + edge + (delayed ? "-delayed" : "-immediate"), edge, delayed
                }))
            }
        }
    }
    return cases
}

function firstClick(item, data) {
    const point = position(item, data.edge)
    mouseMove(appWin.footer, 2, 2)
    if (data.delayed && data.text) showHint(item, data.text, point)
    else {
        mouseMove(item, point[0], point[1])
        if (data.delayed) wait(420)
        verify(!findChild(appWin, "settingsHintSlot").body)
    }
    mouseClick(item, point[0], point[1])
}

function adjacentButtons() {
    const toggle = prepare(rows().find(row => row.tag === "network.disconnect"))
    const row = findChild(detailPage(), "connection-u-home")
    const edit = findChild(row, "connectionEdit")
    let parentClicks = 0, edits = 0
    row.clicked.connect(() => ++parentClicks)
    edit.clicked.connect(() => ++edits)
    showHint(edit, "Edit")
    mouseMove(toggle, toggle.width / 2, toggle.height / 2)
    mouseClick(toggle)
    compare(fakeNetwork.calls.filter(c => c === "DeactivateConnection:u-home").length, 1)
    compare(edits, 0)
    mouseMove(appWin.footer, 2, 2)
    showHint(toggle, "Disconnect")
    mouseMove(edit, edit.width / 2, edit.height / 2)
    mouseClick(edit)
    compare(edits, 1)
    compare(parentClicks, 0)
    verify(detailPage().editing)
}

function denseSettings() {
    appWin.width = 320
    appWin.height = 480
    tryCompare(appWin, "isNarrow", true)
    appWin.selectCategory("network")
    findBack()
    const page = detailPage()
    const connections = []
    for (let i = 0; i < 20; ++i)
        connections.push(Object.assign({}, page.connections[0], {uuid: "saved-" + i}))
    page.connections = connections
    page.connectionKeys = connections.map(row => row.uuid)
    const row = findChild(page, "connection-saved-10")
    const toggle = control("connectionToggle", row)
    const slot = findChild(appWin, "settingsHintSlot")
    const reserved = bounds(slot)
    const scroll = page.flickable.contentY
    showHint(toggle, "Disconnect")
    compare(slot.body.host, "reserved")
    compare(slot.body.parent, slot)
    compare(bounds(slot.body), reserved)
    compare(page.flickable.contentY, scroll)
    mouseClick(toggle)
    compare(fakeNetwork.calls.filter(c => c === "DeactivateConnection:saved-10").length, 1)
    mouseClick(slot)
    verify(!page.editing)
    compare(bounds(slot), reserved)
}

function monitorDrag(group) {
    const item = prepare({page: "display", group, key: "monitor-HDMI-A-1"})
    const area = Array.from(item.children).find(child => !!child.contextRequested)
    let rights = 0
    area.clicked.connect(button => { if (button === Qt.RightButton) ++rights })
    const stage = item.parent
    const x = Math.floor(item.width / 2), y = Math.floor(item.height / 2)
    const start = item.mapToItem(stage, x, y)
    function move(sequence) {
        for (let step = 1; step <= 3; ++step) {
            sequence.move(0, stage, start.x - step * 12, start.y).commit()
            wait(25)
        }
    }
    const held = touchEvent(stage)
    held.press(0, stage, start.x, start.y).commit()
    wait(holdInterval + 60)
    compare(rights, 1)
    verify(area.holdCommitted)
    move(held)
    verify(area.holdCommitted)
    held.release(0, stage, start.x - 36, start.y).commit()
    verify(!area.holdCommitted)
    compare(item.mapToItem(stage, x, y), start)
    compare([rights, fakeClient.selectionCount, fakeClient.configCount], [1, 0, 0])
    touch(item, false)
    compare(fakeClient.selectionCount, 1)
    settingsFrames.watchTouch(appWin)
    const canceled = touchEvent(stage)
    canceled.press(0, stage, start.x, start.y).commit()
    move(canceled)
    verify(item.mapToItem(stage, x, y).x < start.x)
    verify(settingsFrames.cancelTouch(appWin))
    compare(item.mapToItem(stage, x, y), start)
    compare([rights, fakeClient.selectionCount, fakeClient.configCount], [1, 1, 0])
    touch(item, false)
    compare(fakeClient.selectionCount, 2)
    mouseDrag(item, x, y, 28, 12)
    compare(fakeClient.configCount, 1)
    compare(fakeClient.selectionCount, 2)
    const first = fakeClient.lastConfig.x
    const drag = touchEvent(item)
    drag.press(0, item, x, y).commit()
    drag.move(0, item, x - 15, y).commit()
    drag.move(0, item, x - 30, y).commit()
    drag.release(0, item, x - 30, y).commit()
    compare(fakeClient.configCount, 2)
    verify(fakeClient.lastConfig.x < first)
    compare(fakeClient.selectionCount, 2)
    touch(item, false)
    compare(fakeClient.selectionCount, 3)
    compare(rights, 1)
    compare(fakeClient.configCount, 2)
}

function changeState(data) {
    const from = rows().find(row => row.tag === data.from)
    verify(!!from, data.from)
    const item = prepare(from)
    const page = detailPage()
    verify(item.enabled)
    showHint(item, from.text)
    const slot = findChild(appWin, "settingsHintSlot")
    const previous = slot.body
    const before = bounds(item)
    if (data.key === "bluetoothAdapterRename") {
        page.powered = data.state.powered
        findChild(page, "bluetoothAdapterName").text = data.state["adapterField.text"]
    } else if (data.key === "deviceRename") {
        findChild(page, "deviceName").text = data.state["nameField.text"]
    } else if (data.page === "inputs") fakeInputClient.available = data.state["inputClient.available"]
    else if (data.state.sameKeys) fakeShortcutClient.resetShortcut(data.state.id)
    else if (data.state["shortcutClient.capturing"]) page.startCapture(data.state.id)
    else fakeShortcutClient.available = data.state["shortcutClient.available"]
    // Replacing the shortcuts model destroys the old Repeater delegate.
    // An availability warning can also move the row below the pointer.
    verify(waitForPolish(appWin))
    const current = control(data.key, page)
    if (current !== item || bounds(current).some((n, i) => n !== before[i])) {
        verify(!previous || !previous.visible)
        mouseMove(appWin.footer, 2, 2)
    }
    if (slot.body) compare(slot.body.source, current)
    showHint(current, data.text)
    compare(current.enabled, false)
    return current
}

function transitions() {
    const cases = rows()
    const result = []
    for (const t of hoverExpectations.transitions) {
        const data = cases.find(row => row.tag === t.from)
        if (data) result.push(Object.assign({}, data, {tag: t.from + "/" + Object.keys(t.set)[0], set: t.set}))
    }
    compare(result.length, 13)
    return result
}

function hideHint(data) {
    const item = prepare(data)
    const page = detailPage()
    showHint(item, data.text)
    const slot = findChild(appWin, "settingsHintSlot")
    const body = slot.body
    for (const key of Object.keys(data.set)) {
        if (key === "editing") page.edit("u-home")
        else if (key === "form.security") findChild(page, "connectionEditorLoader").item.set("security", "none")
        else if (key === "shortcutClient.capturing") fakeShortcutClient.cancelCapture()
        else page[key] = data.set[key]
    }
    verify(!item || !item.visible)
    verify(!body || !body.visible)
    verify(!slot.body)
    let replacements = 0
    function changed() { if (slot.body) ++replacements }
    slot.bodyChanged.connect(changed)
    wait(420)
    slot.bodyChanged.disconnect(changed)
    compare(replacements, 0)
    verify(!slot.body)
}

function replaceHint(data) {
    const cases = rows()
    const before = cases.find(row => row.tag === data.tag)
    const after = cases.find(row => row.tag === data.next)
    const item = prepare(before)
    const slot = findChild(appWin, "settingsHintSlot")
    showHint(item, before.text)
    const previous = slot.body
    const page = detailPage()
    if (before.key === "connectionToggle")
        page.connections = [Object.assign({}, page.connections[0], {state: after.state["savedRow.row.state"]})]
    else if (before.key === "deviceConnect")
        page.devices = [Object.assign({}, page.devices[0], {
            paired: after.state["device.paired"], connected: after.state["device.connected"]
        })]
    else item.checked = after.state.checked
    verify(!previous || !previous.visible)
    verify(!slot.body)
    // Do not move the pointer to restart the timer: changing text alone
    // must replace the old hint, and only the new message may be shown.
    tryVerify(() => !!slot.body, 1500)
    compare(slot.body.source, item)
    compare(slot.body.text, after.text)
    showHint(item, after.text)
    const check = Effects.button(after, item, null)
    mouseClick(item)
    check(true)
}

function check(data, tap) {
    const item = data.from ? changeState(data) : prepare(data)
    compare(item.enabled, !data.disabled, data.tag)
    const area = Array.from(item.children).find(child => !!child.contextRequested)
    verify(!!area, data.tag + " missing ClickArea")
    const target = area.target
    const combo = target && target.popup
    const effect = Effects.button(data, item, combo)
    const signal = !target ? fakeClient.selectionCountChanged
                 : combo ? combo.aboutToShow
                 : data.direction ? target.valueModified : target.clicked
    let left = 0, right = 0, other = 0
    if (item.parent) {
        for (const sibling of item.parent.children) {
            if (sibling !== item && sibling.clicked && sibling.inputArea)
                sibling.clicked.connect(() => ++other)
        }
    }
    signal.connect(() => ++left)
    area.contextRequested.connect(() => ++right)
    if (!target) area.clicked.connect(button => { if (button === Qt.RightButton) ++right })
    for (let parent = item.parent; parent; parent = parent.parent) {
        if (parent.inputArea) parent.clicked.connect(() => ++other)
    }
    const before = fakeBluetooth.calls.filter(call => call.startsWith("Set")).length
    const expected = data.disabled ? 0 : 1
    if (data.edge) {
        firstClick(item, data)
        compare(left, expected, data.tag)
        compare(other, 0)
        effect(true)
        if (combo) {
            const row = comboRow(target, target.count > 1 && target.currentIndex === 0 ? 1 : 0)
            const choice = Effects.choice(data, target, row.index)
            let activated = 0
            target.activated.connect(() => ++activated)
            firstClick(row, data)
            compare(activated, 1, data.tag + " popup")
            choice()
        }
        return
    }
    if (tap) {
        touch(item, false)
        tryVerify(() => left === expected, 500, data.tag + " tap " + left)
        compare(other, 0)
        compare(right, 0)
        effect(true)
        if (combo) {
            const row = comboRow(target, target.count > 1 && target.currentIndex === 0 ? 1 : 0)
            const choice = Effects.choice(data, target, row.index)
            let activated = 0
            target.activated.connect(() => ++activated)
            mouseClick(row)
            compare(activated, 1)
            choice()
        }
        return
    }
    mouseMove(item, item.width / 2, item.height / 2)
    mouseClick(item, item.width / 2, item.height / 2, Qt.RightButton)
    compare(left, 0)
    const mouseRight = area.mode === ClickArea.Normal ? expected : 0
    compare(right, mouseRight, data.tag + " right click")
    effect(false)
    if (data.text) mouseMove(appWin.footer, 2, 2)
    const held = touch(item, true, () => [right - mouseRight, left, other])
    compare(held, [expected, 0, 0], data.tag + " before release")
    compare(right - mouseRight, expected, "hold")
    effect(false)
    compare(left, 0)
    compare(other, 0)
    if (data.text) showHint(item, data.text)
    else mouseMove(item, item.width / 2, item.height / 2)
    mouseClick(item)
    tryVerify(() => left === expected, 500, data.tag + " first click " + left)
    compare(other, 0)
    effect(true)
    if (data.key === "bluetoothAdapterRename" || data.key === "deviceRename")
        compare(fakeBluetooth.calls.filter(call => call.startsWith("Set")).length - before, expected)
    if (combo) {
        const row = comboRow(target, target.count > 1 && target.currentIndex === 0 ? 1 : 0)
        const choice = Effects.choice(data, target, row.index)
        let activated = 0
        target.activated.connect(() => ++activated)
        touch(row, true)
        compare(activated, 0)
        touch(row, false)
        compare(activated, 1)
        choice()
    }
}

function control(name, root) {
    const item = findChild(root || detailPage(), name)
    verify(!!item, name)
    reveal(item)
    return item
}

function touch(item, longPress, snapshot) {
    const x = Math.floor(item.width / 2), y = Math.floor(item.height / 2)
    const sequence = touchEvent(item)
    sequence.press(0, item, x, y).commit()
    if (longPress) wait(holdInterval + 60)
    const beforeRelease = snapshot ? snapshot() : null
    sequence.release(0, item, x, y).commit()
    wait(1)
    return beforeRelease
}

function cancel(item) {
    const sequence = touchEvent(item)
    sequence.press(0, item, 2, 2).commit()
    sequence.move(0, item, 2, -30).commit()
    sequence.release(0, item, 2, 2).commit()
}

function comboRow(combo, index) {
    tryCompare(combo.popup, "opened", true)
    const list = combo.popup.contentItem
    list.positionViewAtIndex(index, ListView.Contain)
    tryVerify(() => !!list.itemAtIndex(index))
    const row = list.itemAtIndex(index)
    reveal(row)
    return row
}

function combos() {
    const fields = ["connectionMetered", "connectionSecurity", "connectionMac", "connectionPasswordStorage",
                    "connectionPhase2", "connectionEapMethod", "ipv4Method", "ipv6Method", "mimeTypePicker"]
    return rows().filter(row => row.key.endsWith("Combo") || fields.includes(row.key)
                        || row.key.startsWith("app-") || row.key.startsWith("single-"))
}

function comboEdges() {
    const result = []
    for (const row of combos())
        for (const delayed of [true, false])
            for (const edge of ["center", "left", "right", "top", "bottom"])
                result.push(Object.assign({}, row, {edge, delayed,
                    tag: row.tag + "-" + edge + (delayed ? "-delayed" : "-immediate")}))
    return result
}

function dialogs() {
    const result = []
    for (const row of rows()) {
        if (!["confirmMove", "cancelMove", "pinDialogOk", "pinDialogCancel",
              "forgetConfirm", "forgetCancel"].includes(row.key)) continue
        for (const tap of [true, false])
            result.push(Object.assign({}, row, {narrowDialog: true, tap,
                tag: row.tag + (tap ? "-tap" : "-mouse")}))
    }
    return result
}

function touchChoice(row, label) {
    let contexts = 0
    row.inputArea.contextRequested.connect(() => ++contexts)
    mouseClick(row, row.width / 2, row.height / 2, Qt.RightButton)
    compare(contexts, 1, label + " right")
    compare(touch(row, true, () => contexts), 2, label + " before release")
    compare(contexts, 2, label + " hold")
    touch(row, false)
    compare(contexts, 2, label + " tap")
}

function comboChoices(data) {
    const combo = prepare(data)
    const count = combo.count
    verify(count > 0)
    let activations = []
    combo.activated.connect(index => activations.push(index))
    for (let i = 0; i < count; ++i) {
        for (const useTouch of (data.edge ? [false] : [true, false])) {
            // A choice can change the layout or start an asynchronous save.
            tryCompare(combo, "enabled", true)
            reveal(combo)
            mouseMove(combo, combo.width / 2, combo.height / 2)
            mouseClick(combo)
            const row = comboRow(combo, i)
            compare(row.index, i, data.tag + " choice index")
            const effect = Effects.choice(data, combo, i)
            if (data.edge) firstClick(row, data)
            else {
                mouseMove(row, row.width / 2, row.height / 2)
                if (useTouch) touchChoice(row, data.tag + " choice " + i)
                else mouseClick(row)
            }
            tryCompare(combo.popup, "visible", false)
            compare(activations, [i], data.tag)
            effect()
            activations = []
        }
    }
}

function positionTap(edge) {
    const indicator = prepare({page: "display", key: "xSpin", direction: "up"})
    const spin = findChild(findChild(detailPage(), "monitorForm"), "xSpin")
    const before = bounds(indicator)
    const local = position(indicator, edge)
    const scene = appWin.contentItem
    const point = indicator.mapToItem(scene, local[0], local[1])
    let modified = 0
    spin.valueModified.connect(() => ++modified)
    const sequence = touchEvent(scene)
    sequence.press(0, scene, point.x, point.y).commit()
    // Let the input device change reach the layout. A stationary finger
    // must not follow the indicator if the form reflows during the press.
    appWin.update()
    const rendered = waitForRendering(indicator)
    const during = bounds(indicator)
    const atPress = [modified, fakeClient.configCount]
    sequence.release(0, scene, point.x, point.y).commit()
    verify(rendered)
    compare(during, before)
    compare(atPress, [0, 0])
    compare(modified, 1)
    compare(fakeClient.configCount, 1)
    compare(fakeClient.lastConfig, {x: 1921, y: 0})
}

function monitorInput() {
    clickRow("display")
    const form = findChild(detailPage(), "monitorForm")
    const combo = control("resolutionCombo", form)
    let activated = 0
    combo.activated.connect(() => ++activated)
    touch(combo, true)
    cancel(combo)
    verify(!combo.popup.visible)
    touch(combo, false)
    const row = comboRow(combo, 1)
    compare(fakeClient.configCount, 0)
    touch(row, true)
    compare(activated, 0)
    touch(row, false)
    tryCompare(combo.popup, "visible", false)
    compare(activated, 1)
    compare(fakeClient.configCount, 1)
    compare(fakeClient.lastConfig.width, 1920)

    const spin = control("scaleSpinBox", form)
    let modified = 0
    spin.valueModified.connect(() => ++modified)
    for (const indicator of [spin.up.indicator, spin.down.indicator]) {
        const before = modified
        touch(indicator, true)
        cancel(indicator)
        compare(modified, before)
        touch(indicator, false)
        compare(modified, before + 1)
        compare(fakeClient.configCount, modified + 1)
        compare(spin.value, before ? 100 : 105)
        compare(fakeClient.lastConfig.scale, spin.value / 100)
    }
    spin.value = spin.to
    touch(spin.up.indicator, false)
    compare(modified, 2)
    spin.value = spin.from
    touch(spin.down.indicator, false)
    compare(modified, 2)
    mouseClick(spin.up.indicator)
    compare(spin.value, 55)
    appWin.requestActivate()
    tryCompare(appWin, "active", true)
    spin.contentItem.forceActiveFocus()
    // Window activation can precede delivery of focus to the editor.
    tryCompare(appWin, "activeFocusItem", spin.contentItem)
    verify(spin.contentItem.activeFocus)
    keyClick(Qt.Key_A, Qt.ControlModifier)
    for (const key of [Qt.Key_1, Qt.Key_2, Qt.Key_5, Qt.Key_Return]) keyClick(key)
    compare(spin.value, 125)
}

function bluetoothDrag() {
    appWin.requestActivate()
    tryCompare(appWin, "active", true)
    clickRow("bluetooth")
    const page = detailPage()
    const power = control("bluetoothPower")
    const indicator = power.indicator
    const y = Math.floor(indicator.height / 2)
    const right = indicator.width - 3
    let toggled = 0
    power.toggled.connect(() => ++toggled)
    function counts(n) {
        compare(toggled, n)
        compare(fakeBluetooth.calls.filter(call => call.startsWith("SetPowered:")).length, n)
    }
    touch(power, true)
    cancel(power)
    counts(0)
    touch(power, false)
    counts(1)
    for (const end of [right, 3]) {
        const sequence = touchEvent(indicator)
        sequence.press(0, indicator, right, y).commit()
        sequence.move(0, indicator, 3, y).commit()
        sequence.move(0, indicator, end, y).commit()
        sequence.release(0, indicator, end, y).commit()
        counts(end === right ? 1 : 2)
    }
    mouseDrag(indicator, right, y, 3 - right, 0)
    counts(3)
    appWin.requestActivate()
    tryCompare(appWin, "active", true)
    power.forceActiveFocus()
    tryCompare(power, "activeFocus", true)
    keyClick(Qt.Key_Space)
    counts(4)
    page.devices = Array.from({length: 30}, (_, i) => Object.assign({}, page.devices[0], {address: "D" + i}))
    page.deviceKeys = page.devices.map(device => device.address)
    reveal(power)
    const view = page.flickable
    const start = view.contentY
    const point = indicator.mapToItem(view, right, y)
    const drag = touchEvent(view)
    drag.press(0, view, point.x, point.y).commit()
    // Use a stationary reference frame. Quick can compress several updates
    // arriving within one frame before Flickable has acquired the grab.
    for (let i = 1; i <= 5; ++i) {
        drag.move(0, view, point.x, point.y - 12 * i).commit()
        wait(25)
    }
    const dragging = view.dragging
    drag.release(0, view, point.x, point.y - 60).commit()
    verify(dragging)
    tryVerify(() => view.contentY > start)
    counts(4)
}
