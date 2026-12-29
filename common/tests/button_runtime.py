# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Compare Qt Test's -v2 assertion locations and PASS tags to reviewed branches."""

from collections import Counter, defaultdict
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from typing import NamedTuple


class Exact(NamedTuple):
    fragment: str
    count: int


class EachFrame(NamedTuple):
    start: str
    assertions: tuple


class HintPerClick(NamedTuple):
    click: str


BINARIES = {
    "osk": "pane-osk-layout-test",
    "portal": "pane-portal-consent-dialog-test",
    "polkit-agent": "pane-polkit-dialog-test",
    "lockscreen": "pane-lockscreen-ui-test",
    "settings-application": "pane-settings-navigation-test",
    "shell": "pane-shell-ui-test",
}


def settings_hint(count):
    # A state transition already displays the old and new hints. Neither
    # display substitutes for the subsequent delayed click at the given point.
    return [Exact(fragment, count) for fragment in (
        "slot.body.visible && slot.body.source === button", "verify(waitForRendering(body))",
        "compare(body.pageText, text)", "compare(body.text, text)", "verify(body.opacity > 0",
        "compare(bounds(button), before)", "verify(box[0] >= 0", "verify(settingsFrames.hasText(body)",
    )] + [EachFrame("verify(waitForRendering(body))",
                   ("verify(settingsFrames.hasText(body)", "verify(Math.min(rect[2], box[2])"))]


def shell_hint(count):
    # Text can span several rendered pages; each invocation must at least
    # verify one frame and one protected rectangle, then reassemble the text.
    return [Exact(fragment, count) for fragment in (
        "host.body.visible && host.body.source === source", "compare(body.text, expected)",
        "verify(body.pageCount > 0)", "compare(pages, expected)",
    )] + [('tryCompare(body, "page", i, 3000)', count),
          EachFrame('tryCompare(body, "page", i, 3000)', (
              "verify(waitForRendering(item)", "compare(body.source, source)",
              "verify(body.visible && body.opacity > 0", "compare(current, before)",
              "verify(x >= r.x + r.width", "verify(ink > 3"))]


def shell_actions(name, mode):
    """Count exercise() calls, including openers, submenu items and confirmations."""
    if name == "launcherExitZone":
        return ["verify(!panel.requestedOpen)"]
    if name in ("pair", "connect", "disconnect"):
        return ['compare(bluetooth.calls, [name + ":01"]']
    checks = []
    actions = 1
    if name in ("powerProfileCombo", "hiddenSecurity"):
        choices = 3 if name == "powerProfileCombo" else 4
        actions = choices + int(name == "hiddenSecurity")
        checks += [Exact(fragment, choices) for fragment in (
            'tryCompare(combo.popup, "opened", true)', 'tryCompare(combo.popup, "visible", false)',
            "compare(combo.currentIndex, index)")]
        if mode == "mouse":
            checks.append(Exact("compare(combo.currentIndex, old)", choices))
        if name == "powerProfileCombo":
            checks.append(Exact("compare(profileClient.current, i)", choices))
    elif name in ("volumeSlider", "brightnessSlider"):
        devices = 1 if name == "volumeSlider" else 2
        actions = devices * 2
        checks.append(Exact("compare(box.selected, box.devices[i][box.idKey])", devices))
    elif name in ("logoutAction", "suspendAction", "rebootAction", "poweroffAction", "cancel"):
        actions = 2 if name == "suspendAction" else 3
        checks.append("compare(session.requests, name")
    elif name in ("hiddenCancel", "hiddenConnect") or name.startswith("2-menu"):
        actions = 2
    elif name == "forget":
        checks += ["compare(bluetooth.calls, [])", 'compare(bluetooth.calls, [name + ":01"]']
    checks.append(Exact("compare(actions, enabled ? 1 : 0", actions))
    if mode == "mouse":
        checks.append(Exact("compare(actions, 0, button.objectName)", 2 * actions))
    return checks


def expected_rows(module, plan, hover):
    """Generate independently of the UI suite's _data() implementation."""
    rows = defaultdict(dict)

    def add(test, tags, *checks):
        for tag in tags:
            if tag in rows[test]:
                raise ValueError(f"duplicate expected {test}({tag})")
            rows[test][tag] = checks

    # Each shared Input.exercise invocation checks ten first clicks, right
    # click, then both before and after release for long and short contacts.
    if module == "osk":
        codes = [1, *range(2, 14), *range(16, 28), *range(30, 42), 43,
                 *range(44, 54), *range(59, 69), 87, 88]
        tags = ["code" + str(code) for code in codes]
        tags += ["key" + key for key in plan["osk"].split()]
        add("test_keys", tags, ("compare(triggered.count,", 15),
            "compare(touchClicks.signalArguments[0][0], Qt.RightButton)",
            "compare(touchClicks.signalArguments[0][0], Qt.LeftButton)")
    elif module in ("portal", "polkit-agent"):
        assertion = "compare(clicks.count," if module == "portal" else "compare(request.submissions,"
        add("test_controls", plan[module].split(), (assertion, 15),
            ("test.compare(contexts.count, hold && enabled", 4))
    elif module == "lockscreen":
        tags = ["pin-padKey" + n for n in "0123456789"] + ["pin-padBackspace"]
        tags += ["password-key" + c for c in "`1234567890-=qwertyuiop[]\\asdfghjkl;'zxcvbnm,./"]
        tags += ["password-" + key for key in plan[module].split()]
        for prefix in ("pin-", "password-"):
            tags += [prefix + key + busy for key in ("lockModeSwitch", "lockSubmit")
                     for busy in ("", "-busy")]
        tags += ["pin-padKey0-busy", "password-keya-busy"]
        add("buttons", tags, ("QCOMPARE(clicks.count(),", 17),
            ("QCOMPARE(contexts.count(), int(hold && !busy))", 4))
    elif module in ("shell", "settings-application"):
        hints = {case["id"]: case for target in hover["targets"]
                 if target["source"].startswith(module + "/") for case in target["cases"]}
        changes = [(t["from"], next(iter(t["set"]))) for t in hover["transitions"]
                   if t["from"] in hints]
        edges = [f"{edge}-{delay}" for edge in ("left", "right", "top", "bottom", "center")
                 for delay in ("delayed", "immediate")]
        if module == "settings-application":
            combo_fields = {"connectionMetered", "connectionSecurity", "connectionMac",
                            "connectionPasswordStorage", "connectionPhase2", "connectionEapMethod",
                            "ipv4Method", "ipv6Method", "mimeTypePicker"}
            tags = [page + "/" + key for page, names in plan[module].items()
                    for key in names.split()]
            combos = {page + "/" + key for page, names in plan[module].items()
                      for key in names.split() if key.endswith("Combo") or key in combo_fields
                      or key.startswith(("app-", "single-"))}
            choices = plan["settingsComboChoices"]
            if combos != choices.keys():
                raise ValueError(f"unmatched combo counts: {sorted(combos ^ choices.keys())}")
            calls = 'compare(actions.concat(writes), expected, data.tag + " client calls")'
            activated = "compare(activations, [i], data.tag)"
            for tag, count in choices.items():
                if type(count) is not int or count < 1:
                    raise ValueError(f"{tag}: invalid choice count {count}")
                add("test_comboChoices", [tag], Exact(activated, count * 2), Exact(calls, count * 2),
                    Exact('compare(contexts, 2, label + " hold")', count),
                    Exact('compare(contexts, 2, label + " tap")', count))
                add("test_comboEdges", [tag + "-" + edge for edge in edges],
                    Exact(activated, count), Exact(calls, count))
            dialogs = {"network/editor/forgetConfirm", "network/editor/forgetCancel",
                       "shortcuts/confirmMove", "shortcuts/cancelMove"}
            dialogs.update(f"lock/{mode}/pinDialog{button}" for mode in ("set", "change", "remove")
                           for button in ("Ok", "Cancel"))
            for tag in tags + list(hints):
                # Opening a combo and picking its item each have an effect.
                extra = int(tag in combos)
                checks = ['"hold")', '" first click "', '" right click"', '" before release"',
                          Exact(calls, 3 + extra)]
                tap = ['" tap "', "compare(right, 0)", Exact(calls, 1 + extra)]
                previous = 2 if hints.get(tag, {}).get("from") else 0
                if tag in hints:
                    checks += settings_hint(previous + 1)
                if previous:
                    tap += settings_hint(previous)
                add("test_button", [tag], *checks)
                add("test_tap", [tag], *tap)
                if tag in dialogs:
                    add("test_narrowDialog", [tag + "-mouse"], *checks)
                    add("test_narrowDialog", [tag + "-tap"], *tap)
                first = ["compare(left, expected, data.tag)", "compare(other, 0)", Exact(calls, 1 + extra)]
                if tag in combos:
                    first.append('compare(activated, 1, data.tag + " popup")')
                for edge in edges:
                    delayed = tag in hints and edge.endswith("delayed")
                    displays = previous + int(delayed)
                    evidence = settings_hint(displays) if displays else []
                    if not delayed:
                        evidence.append('verify(!findChild(appWin, "settingsHintSlot").body)')
                    add("test_firstClick", [tag + "-" + edge], *first, *evidence)
            add("test_replaceHint", ["network.disconnect", "device.pair", "device.connect",
                                     "connection.show", "connection.hide"],
                "verify(!previous || !previous.visible)", "compare(slot.body.source, item)",
                "compare(slot.body.text, after.text)", Exact(calls, 1), *settings_hint(2))
            add("test_hideHint", [a + "/" + b for a, b in changes],
                ("verify(!slot.body)", 2), "compare(replacements, 0)", *settings_hint(1))
            add("test_denseSettings", [""], "compare(bounds(slot.body), reserved)",
                'compare(fakeNetwork.calls.filter(c => c === "DeactivateConnection:saved-10")',
                *settings_hint(1))
            # Hold then move, cancellation, mouse drag and touch drag must
            # each complete. A final configuration count alone misses holds.
            add("test_monitorDrag", ["wide", "narrow"],
                ("verify(area.holdCommitted)", 2), "verify(!area.holdCommitted)",
                ("compare(rights, 1)", 2),
                ("compare(item.mapToItem(stage, x, y), start)", 2),
                "compare([rights, fakeClient.selectionCount, fakeClient.configCount], [1, 0, 0])",
                "compare(fakeClient.selectionCount, 1)",
                "verify(item.mapToItem(stage, x, y).x < start.x)",
                "verify(settingsFrames.cancelTouch(appWin))",
                "compare([rights, fakeClient.selectionCount, fakeClient.configCount], [1, 1, 0])",
                ("compare(fakeClient.selectionCount, 2)", 3), "compare(fakeClient.configCount, 1)",
                ("compare(fakeClient.configCount, 2)", 2), "verify(fakeClient.lastConfig.x < first)",
                "compare(fakeClient.selectionCount, 3)")
        else:
            for tag, case in hints.items():
                previous = int(bool(case.get("from")))
                visible = case.get("hintWhen", True)
                checks = shell_hint(previous + int(visible))
                if not visible:
                    # showHintAt checks absence after the delay. An enabled
                    # button also checks absence after the click.
                    checks.append(Exact("verify(!host.body || !host.body.visible)",
                                        1 + int(case.get("enabled", True))))
                add("test_shellHover", [tag], "compare(clicks, row.enabled", *checks)
                for edge in edges:
                    if edge != "center-delayed":
                        add("test_shellFirstClick", [tag + "-" + edge], "compare(clicks, row.enabled",
                            *(checks if edge.endswith("delayed") else shell_hint(previous)))
                if not tag.startswith("tray."):
                    add("test_shellHintInput", [tag], Exact("compare(contexts, row.enabled ? (hold", 2),
                        Exact("compare(clicks, 0)", 2), "compare(clicks, row.enabled",
                        "compare(contexts, row.enabled ? 2 : 0)", *shell_hint(previous))
            for tag, change in changes:
                add("test_shellHover", [tag + "-hide-" + change],
                    "tryVerify(() => !button || !button.visible)", *shell_hint(1))
            for only in ("false", "true"):
                for menu in ("false", "true"):
                    count = (4 if only == "true" else 2) if menu == "true" else 0
                    add("test_trayInput", [f"menuOnly-{only}-hasMenu-{menu}"],
                        Exact("compare(popup.visible, context && data.hasMenu)", 5),
                        Exact("compare(fakeTray.calls.slice(3)", count),
                        Exact("compare(fakeTray.calls, [[\"Sync\", method", 5 - count), *shell_hint(5))
            add("test_trayMenuInput", ["mouse", "touch", *edges],
                "verify(!disabled.enabled)", Exact("compare(popup.visible, id !== 2)", 4),
                Exact("compare(actions, enabled ? 1 : 0", 5))
            for gesture, count in (("right", 1), ("hold", 2)):
                add("test_bluetoothContext",
                    [state + "-" + gesture for state in ("connected", "paired", "unpaired")],
                    'compare(menu.itemAt(0).text, "Forget")', "compare(menu.opened, data.paired)",
                    *(Exact(fragment, count) for fragment in (
                        "compare(contexts, 1)", "compare(openings, expected)",
                        "compare(menu.visible, data.paired)", "compare(clicks, 0)", "compare(bluetooth.calls, [])")))
            for test, names in plan[module].items():
                match = re.fullmatch(r"test_(.+)Input", test)
                if not match:
                    raise ValueError(f"invalid shell input test name: {test}")
                suite = match.group(1)
                for name in names.split():
                    for mode in ("mouse", "tap"):
                        checks = shell_actions(name, mode)
                        if test == "test_taskbarMenuInput":
                            checks.append("compare(windows.centeredIds,")
                            if name.startswith("2-"):
                                checks.append('tryCompare(sub, "opened", true)')
                        if test == "test_windowButtonInput":
                            checks += ["compare(iconActions, 0)", "compare(windows.centeredIds,"]
                        gestures = []
                        if name == "launcherExitZone":
                            gestures = [Exact("compare(rights, 1)", 1), Exact("compare(rights, 2)", 1),
                                        "verify(panel.requestedOpen)"]
                        add(test, [name + "-" + mode], *checks, *gestures)
                        if mode == "tap":
                            add("test_nonHintFirstClick",
                                [f"{suite}-{name}-mouse-{edge}" for edge in edges], *checks)
            add("test_backgroundInput", [""], "compare(settingsApp.opened, previous)")
            add("test_denseShellHintFallback",
                [side + str(i) for side in ("top", "bottom") for i in (7, 8, 9)],
                Exact("compare(layout(), before)", 3), 'compare(applications.launchedIds, ["editor"',
                *shell_hint(2))
            add("test_denseFavoriteHint", [""], "verify(slot.body.pageCount > 1)",
                'compare(applications.launchedIds, ["app2"])', *shell_hint(2))
            for edge in edges:
                # The number exposed at each end depends on the viewport.
                # The suite compares the actual index list at both ends.
                click = "compare(windows.activatedIds, [i + 1])"
                add("test_overflowTaskbar", ["top-" + edge, "bottom-" + edge],
                    Exact("compare(visible, Array.from", 2), (click, 2),
                    "verify(exposed(list.itemAtIndex(39)))",
                    *([HintPerClick(click)] if edge.endswith("delayed") else []))
            for pair in ("00", "11", "10", "01"):
                add("test_taskbarVisibleHintAndFirstClick", [side + pair for side in ("top", "bottom")],
                    "compare(windows.activatedIds, [data.click + 1])", *shell_hint(1 + int(pair[0])))
            add("test_taskbarExternalFocusAndRightClick", [""], "compare(windows.activatedIds, [5])")
            add("test_taskbarTouchShortLongAndCancel", [""], "compare(menuOpenCount, 1)")
            add("test_taskbarTouchExitAndReturnCancel", ["short", "long"],
                "compare([menus, windows.activatedIds.length], [0, 0])",
                "compare([menus, windows.activatedIds.length], [1, 1])")
            add("test_taskbarPressReplacementAndCancellation", [""],
                Exact("compare(windows.activatedIds, [])", 2), Exact("compare(windows.activatedIds, [1]", 10),
                *shell_hint(5))
    return rows


def verify_trace(stream, rows, sources):
    """Count only assertions reported for this exact function and data tag."""
    status = re.compile(r"^(INFO|PASS|SKIP|FAIL!)\s*:\s+(?:\w+::)+(\w+)\((.*?)\)(?: |$)")
    location = re.compile(r"^\s*Loc: \[(.+)\((\d+)\)\]")
    reached = defaultdict(list)
    passed = Counter()
    errors = []
    current = None
    failed = False
    for line in stream:
        match = status.match(line)
        if match:
            result, name, tag = match.groups()
            failed = result == "FAIL!"
            current = (name, tag) if name in rows else None
            if result in ("FAIL!", "SKIP"):
                errors.append(line.strip())
            elif result == "PASS" and current:
                passed[current] += 1
            continue
        loc = location.match(line)
        if current and loc:
            path, number = loc.groups()
            lines = sources.get(Path(path).resolve())
            if lines and 0 < int(number) <= len(lines):
                statement = lines[int(number) - 1].strip()
                if failed:
                    errors[-1] += f" at {path}:{number}: {statement}"
                    failed = False
                else:
                    reached[current].append(statement)

    for name, expected in rows.items():
        for tag, checks in expected.items():
            key = (name, tag)
            if passed.pop(key, 0) != 1:
                errors.append(f"{name}({tag}): expected exactly one PASS")
                continue
            lines = reached[key]
            counts = Counter(lines)
            required = []
            for check in checks:
                if isinstance(check, HintPerClick):
                    required.extend(shell_hint(sum(check.click in line for line in lines)))
                else:
                    required.append(check)
            for check in required:
                # Counts alone allow earlier frames to mask a skipped check
                # on a later page or after a state transition.
                if isinstance(check, EachFrame):
                    starts = [i for i, line in enumerate(lines) if check.start in line]
                    for frame, (start, end) in enumerate(zip(starts, starts[1:] + [len(lines)]), 1):
                        for fragment in check.assertions:
                            if not any(fragment in line for line in lines[start:end]):
                                errors.append(f"{name}({tag}): missing {fragment!r} in frame {frame}")
                    continue
                fragment, minimum = check if isinstance(check, tuple) else (check, 1)
                count = sum(n for line, n in counts.items() if fragment in line)
                if isinstance(check, Exact) and count != minimum:
                    errors.append(f"{name}({tag}): {fragment!r} count={count}, expected exactly {minimum}")
                elif count < minimum:
                    errors.append(f"{name}({tag}): reached {fragment!r} {count}/{minimum} times")
    for name, tag in passed:
        errors.append(f"{name}({tag}): unreviewed runtime row")
    return errors


def execute(root, build, relative, rows, filters=None):
    module = relative.split("/")[0]
    source = root / relative
    executable = build / BINARIES[module]
    command = [str(executable), "-v2", "-o", "-,txt"]
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
               QML_DISABLE_DISK_CACHE="1")
    if module != "settings-application":
        env["QT_QUICK_CONTROLS_STYLE"] = "Basic"
    files = [source]
    if source.suffix == ".qml":
        text = source.read_text()
        match = re.search(r'\bname:\s*"(\w+)"', text)
        if not match:
            raise ValueError(f"{source}: missing Quick Test name")
        suite = match[1]
        files += [source.parent / js for js in re.findall(r'import\s+"([^"]+\.js)"', text)]
        command += ["-input", str(source)] + [suite + "::" + name for name in (filters or rows)]
    else:
        env.update(LOCK_TEST_BUS="0", DBUS_SESSION_BUS_ADDRESS="disabled:")
        command.extend(filters or rows)
        if executable.stat().st_mtime_ns < source.stat().st_mtime_ns:
            raise ValueError(f"rebuild {executable} after changing {source}")
    sources = {file.resolve(): file.read_text().splitlines() for file in files}
    # Verbose Qt output can be very large with Kirigami warnings.
    with tempfile.TemporaryFile(mode="w+", encoding="utf-8", errors="replace") as trace:
        result = subprocess.run(command, cwd=root / module, env=env, stdout=trace,
                                stderr=subprocess.STDOUT, timeout=3600)
        trace.seek(0)
        errors = verify_trace(trace, rows, sources)
        if result.returncode:
            trace.seek(0)
            errors.insert(0, f"{source}: Qt Test exit {result.returncode}: {trace.read(500)}")
    return errors


def run(root, build, inventory):
    hover = json.loads((root / "common/tests/hover_expectations.json").read_text())
    for relative, tests in inventory["runtime"].items():
        module = relative.split("/")[0]
        rows = expected_rows(module, inventory["branches"], hover)
        methods = {name for group in tests for name in group.split("+")}
        if missing := methods - rows.keys():
            yield f"{relative}: no runtime branch checks for {sorted(missing)}"
            continue
        print(f"{relative}: checking {sum(map(len, rows.values()))} runtime rows", flush=True)
        try:
            errors = execute(root, build, relative, rows)
            if not errors:
                print(f"{relative}: all expected assertions and PASS tags verified", flush=True)
            yield from errors
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            yield f"{relative}: {error}"
