// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
.pragma library
.import QtQuick 2.15 as Quick

// Shared by the Quick Tests for windows with no hover descriptions.
// prepare() restores the initial model and returns the live item, since a
// previous click can close a popup or replace a delegate.
function exercise(test, prepare, check, enabled = true, contexts = null, nativeMouse = false) {
    function observe(item) {
        if (!contexts) return
        const areas = item.children.filter(child => child.contextRequested !== undefined
                                          && child.target === item)
        test.compare(areas.length, 1)
        contexts.target = areas[0]
        test.verify(contexts.valid)
        contexts.clear()
    }
    const initial = prepare()
    test.verify(test.waitForPolish(initial))
    // A Control can draw entirely through its children. Its own update()
    // need not schedule a frame, especially after the last row went idle.
    const window = initial.Quick.Window.window
    test.verify(window !== null && window.visible)
    window.update()
    test.verify(test.waitForRendering(initial))
    for (const delay of [0, 420]) {
        for (let i = 0; i < 5; ++i) {
            const item = prepare()
            observe(item)
            test.verify(item.visible && item.width > 2 && item.height > 2)
            test.compare(item.enabled, enabled)
            const x = Math.floor(item.width / 2)
            const y = Math.floor(item.height / 2)
            const p = [[x, y], [1, y], [Math.floor(item.width) - 1, y],
                       [x, 1], [x, Math.floor(item.height) - 1]][i]
            test.mouseMove(item, -3, -3)
            test.mouseMove(item, p[0], p[1])
            if (delay) test.wait(delay)
            test.mouseClick(item, p[0], p[1])
            check(enabled)
            if (contexts) test.compare(contexts.count, 0)
        }
    }
    const item = prepare()
    observe(item)
    test.mouseClick(item, item.width / 2, item.height / 2, Qt.RightButton)
    check(false)
    if (contexts) test.compare(contexts.count, enabled && !nativeMouse ? 1 : 0)
    for (const hold of [true, false]) {
        const target = prepare()
        observe(target)
        const touch = test.touchEvent(target)
        touch.press(0, target).commit()
        try {
            if (contexts) test.compare(contexts.count, 0)
            if (hold) test.wait(Qt.styleHints.mousePressAndHoldInterval + 80)
            if (contexts) test.compare(contexts.count, hold && enabled ? 1 : 0)
            check(false, hold)
        } finally {
            touch.release(0, target).commit()
        }
        test.wait(0)
        check(!hold && enabled, hold)
        if (contexts) test.compare(contexts.count, hold && enabled ? 1 : 0)
    }
}
