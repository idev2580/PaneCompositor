// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtTest
import "../ui"
import "ButtonInput.js" as Input

TestCase {
    id: test
    name: "OskLayout"
    when: windowShown && keyboardWindow.visible

    property int sentCode: -1
    property var sent: []
    SignalSpy { id: triggered; signalName: "triggered" }
    SignalSpy { id: touchClicks; signalName: "clicked" }
    function sendKey(code, shift, ctrl, alt, meta) {
        sentCode = code
        sent.push([code, shift, ctrl, alt, meta])
    }

    function test_keys_data() {
        const rows = []
        for (const code of [41, 2,3,4,5,6,7,8,9,10,11,12,13,
                            16,17,18,19,20,21,22,23,24,25,26,27,43,
                            30,31,32,33,34,35,36,37,38,39,40,
                            44,45,46,47,48,49,50,51,52,53])
            rows.push({ tag: "code" + code, code })
        for (const code of [1,59,60,61,62,63,64,65,66,67,68,87,88])
            rows.push({ tag: "code" + code, code, fn: true })
        const fixed = { Backspace: 14, Tab: 15, Enter: 28, Up: 103, Space: 57,
                        Hangeul: 122, Left: 105, Down: 108, Right: 106 }
        for (const name in fixed)
            rows.push({ tag: "key" + name, code: fixed[name] })
        for (const name of ["LeftShift", "ShiftLower", "RightShift", "Fn", "Ctrl", "Meta", "Alt"])
            rows.push({ tag: "key" + name, modifier: name.includes("Shift") ? "shift" : name.toLowerCase() })
        return rows
    }

    function test_keys(row) {
        const modifiers = ["shift", "ctrl", "alt", "meta", "fn"]
        function prepare() {
            sent = []
            for (const m of modifiers)
                keyboardWindow[m + "Active"] = m === "fn" && !!row.fn
            const key = findChild(keyboardWindow.contentItem, row.tag)
            verify(key !== null, row.tag)
            tryVerify(() => key.visible && key.width > 2)
            triggered.target = key
            triggered.clear()
            touchClicks.target = key.children.find(child => child.contextRequested !== undefined)
            verify(touchClicks.valid)
            touchClicks.clear()
            return key
        }
        function check(left, held) {
            if (held) {
                compare(touchClicks.count, 1)
                compare(touchClicks.signalArguments[0][0], Qt.RightButton)
            }
            compare(triggered.count, left ? 1 : 0)
            compare(sent, left && row.code ? [[row.code, false, false, false, false]] : [])
            for (const m of modifiers)
                compare(keyboardWindow[m + "Active"], (m === "fn" && !!row.fn) || (left && row.modifier === m))
        }
        Input.exercise(test, prepare, check)
        compare(touchClicks.count, 1)
        compare(touchClicks.signalArguments[0][0], Qt.LeftButton)
        const key = prepare()
        if ([14, 103, 105, 108, 106].includes(row.code)) {
            mousePress(key)
            check(true)
            tryVerify(() => sent.length >= 3)
            mouseRelease(key)
            const count = sent.length
            wait(150)
            compare(sent.length, count)
            verify(sent.every(event => event[0] === row.code))
        }
    }

    OskWindow {
        id: keyboardWindow
        visible: true
        keyboard: test
        controller: ({ colorScheme: "dark", mainColor: "purple" })
    }

    function test_spaceAndHangeul() {
        const space = findChild(keyboardWindow, "keySpace")
        const hangeul = findChild(keyboardWindow, "keyHangeul")
        const left = findChild(keyboardWindow, "keyLeft")
        tryVerify(() => space.width > 0 && hangeul.width > 0)
        compare(hangeul.parent, space.parent)
        compare(hangeul.x, space.x + space.width + space.parent.spacing)
        compare(left.x, hangeul.x + hangeul.width + space.parent.spacing)
        mouseClick(space)
        compare(sentCode, 57)
        mouseClick(hangeul)
        compare(sentCode, 122)
        mouseClick(left)
        compare(sentCode, 105)
    }

    function test_modifiedAndCanceledTouches() {
        keyboardWindow.shiftActive = true
        keyboardWindow.altActive = true
        keyboardWindow.ctrlActive = true
        keyboardWindow.metaActive = true
        const key = findChild(keyboardWindow.contentItem, "code30")
        const other = findChild(keyboardWindow.contentItem, "code31")
        compare(key.label, "A")
        sent = []
        const touch = touchEvent(key)
        touch.press(0, key).commit()
        touch.move(0, other).commit()
        touch.move(0, key).commit()
        touch.release(0, key).commit()
        compare(sent, [])
        touch.press(0, key).commit()
        touch.stationary(0).press(1, other).commit()
        touch.release(0, key).release(1, other).commit()
        compare(sent, [])
        touch.press(0, key).commit()
        touch.release(0, key).commit()
        compare(sent, [[30, true, true, true, true]])
        mouseClick(other)
        compare(sent, [[30, true, true, true, true], [31, false, false, false, false]])
    }
}
