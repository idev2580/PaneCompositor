#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Negative controls for button coverage, in private copies of the UI tests."""

import argparse
import json
from pathlib import Path
import shutil
import tempfile

from button_coverage import discover, ROOT, HERE, INVENTORY
from button_runtime import execute, expected_rows


def replace(file, before, after):
    text = file.read_text()
    if text.count(before) != 1:
        raise ValueError(f"{file}: expected a single mutation site for {before}")
    file.write_text(text.replace(before, after))


def check(errors, reason=None):
    if reason is None:
        if errors:
            raise RuntimeError(errors)
        print("PASS: unmodified control", flush=True)
        return
    evidence = next((error for error in errors if reason in error), None)
    if not evidence:
        raise RuntimeError(f"expected {reason!r}, got {errors}")
    print("PASS:", evidence, flush=True)


def branch_mutations(root, build, plan, hover):
    """Exercise the same tags before and after each isolated ET2 change."""
    shell = root / "shell/tests/tst_shell.qml"
    navigation = root / "settings-application/tests/tst_navigation.qml"
    checks = navigation.with_name("ButtonChecks.js")

    def challenge(source, file, before, after, cases, failure):
        relative = source.relative_to(root).as_posix()
        expected = expected_rows(relative.split("/")[0], plan, hover)
        rows = {name: {tag: expected[name][tag] for tag in tags} for name, tags in cases.items()}
        filters = [name + ":" + tag for name, tags in cases.items() for tag in tags]
        check(execute(root, build, relative, rows, filters))
        original = file.read_text()
        try:
            replace(file, before, after)
            errors = execute(root, build, relative, rows, filters)
            for name, tags in cases.items():
                for tag in tags:
                    label = f"{name}({tag})"
                    check([error for error in errors if label in error], failure)
        finally:
            file.write_text(original)

    challenge(navigation, checks, "showHint(item, data.text, point)",
              "mouseMove(item, point[0], point[1])",
              {"test_firstClick": ["network.disconnect-bottom-delayed", "adapter.blank-top-delayed"]},
              "'verify(waitForRendering(body))' count=")
    challenge(shell, shell,
              "verify(x >= r.x + r.width || x + local.width <= r.x || y >= offset + r.y + r.height\n"
              '                   || y + local.height <= offset + r.y, "Hint overlaps " + r)',
              "continue",
              {"test_shellHover": ["tray.normal"], "test_shellFirstClick": ["tray.normal-top-delayed"]},
              "missing 'verify(x >= r.x + r.width' in frame 1")
    challenge(shell, shell, "i < combo.count; ++i) {", "i < combo.count - 1; ++i) {",
              {"test_controlButtonInput": ["powerProfileCombo-mouse", "powerProfileCombo-tap"],
               "test_nonHintFirstClick": ["controlButton-powerProfileCombo-mouse-center-immediate",
                                          "controlButton-powerProfileCombo-mouse-top-delayed"]},
              "'compare(profileClient.current, i)' count=2, expected exactly 3")
    challenge(shell, shell, "touchButton(zone, true)", "",
              {"test_launcherButtonInput": ["launcherExitZone-mouse", "launcherExitZone-tap"]},
              ": compare(rights, 2)")
    challenge(shell, root / "shell/ui/BluetoothPage.qml", "if (deviceRow.modelData.paired)",
              "if (deviceRow.modelData.paired && !deviceRow.modelData.connected)",
              {"test_bluetoothContext": ["connected-right", "connected-hold"]},
              ": compare(openings, expected)")


def mutations(root, build):
    ui = root / "fixture/ui"
    ui.mkdir(parents=True)
    fixture = ui / "Direct.qml"
    fixture.write_text('Item { Accessible.role: Accessible.Button; '
                       'Accessible.onPressAction: console.log("activated") }')
    expected = {"fixture/ui/Direct.qml": {
        "Direct.Item.1": "root Accessible.role=Accessible.Button onPressAction"}}
    if discover(root) != expected:
        raise RuntimeError("did not find direct accessible button")
    fixture.write_text('Item { Accessible.onPressAction: console.log("activated") }')
    if not discover(root) or discover(root) == expected:
        raise RuntimeError("lost accessible action or missed role removal")
    fixture.write_text("Item { Accessible.role: Accessible.Button }")
    if not discover(root) or discover(root) == expected:
        raise RuntimeError("lost accessible button or missed action removal")
    fixture.write_text("Item {}")
    if discover(root):
        raise RuntimeError("missed removal of accessible button")
    print("PASS: accessible role and action additions/removals")

    plan = json.loads(INVENTORY.read_text())["branches"]
    hover = json.loads((HERE / "hover_expectations.json").read_text())

    def probe(relative, name, tags):
        module = relative.split("/")[0]
        expected = expected_rows(module, plan, hover)[name]
        rows = {name: {tag: expected[tag] for tag in tags}}
        return execute(root, build, relative, rows, [name + ":" + tag for tag in tags])

    for module in ("osk", "shell", "settings-application"):
        folder = root / module
        (folder / "tests").mkdir(parents=True)
        if module == "shell":
            # The connected-device mutation edits product QML. Never follow
            # a writable link back into the checkout.
            shutil.copytree(ROOT / module / "ui", folder / "ui")
        else:
            (folder / "ui").symlink_to(ROOT / module / "ui")
    osk = root / "osk/tests/tst_layout.qml"
    helper = osk.with_name("ButtonInput.js")
    shell = root / "shell/tests/tst_shell.qml"
    navigation = root / "settings-application/tests/tst_navigation.qml"
    checks = navigation.with_name("ButtonChecks.js")
    for file in (osk, helper, shell, navigation, checks, navigation.with_name("ButtonEffects.js"),
                 navigation.with_name("FakeDaemon.qml")):
        shutil.copyfile(ROOT / file.relative_to(root), file)

    def key():
        return probe("osk/tests/tst_layout.qml", "test_keys", ["code41"])

    check(key())
    replace(osk, "function test_keys(row) {", "function test_keys(row) { return;")
    check(key(), "0/15 times")
    shutil.copyfile(ROOT / "osk/tests/tst_layout.qml", osk)
    replace(helper, "const hold of [true, false]", "const hold of [false]")
    check(key(), "13/15 times")

    def monitor(tag):
        return probe("settings-application/tests/tst_navigation.qml", "test_monitorDrag", [tag])

    check(monitor("wide"))
    check(monitor("narrow"))
    replace(checks, "move(held)\n    verify(area.holdCommitted)", "move(held)")
    check(monitor("wide"), "verify(area.holdCommitted)' 1/2 times")
    shutil.copyfile(ROOT / checks.relative_to(root), checks)
    replace(checks, "mouseDrag(item, x, y, 28, 12)", "return;")
    check(monitor("narrow"), "compare(fakeClient.selectionCount, 3)' 0/1 times")

    def choices():
        return probe("settings-application/tests/tst_navigation.qml", "test_comboEdges",
                     ["display/outputCombo-center-immediate"])

    shutil.copyfile(ROOT / checks.relative_to(root), checks)
    check(choices())
    replace(checks, "const count = combo.count", "const count = combo.count - 1")
    check(choices(), "compare(activations, [i], data.tag)' count=1, expected exactly 2")
    shutil.copyfile(ROOT / checks.relative_to(root), checks)
    replace(checks, "            effect()", "            // omit client result")
    check(choices(), 'client calls")\' count=0, expected exactly 2')
    shutil.copyfile(ROOT / checks.relative_to(root), checks)
    branch_mutations(root, build, plan, hover)

    # Leave a valid passing row in place: this fails on missing evidence,
    # not because Quick Test was asked for a nonexistent tag.
    before = "const cases = Object.keys(byId).map(id =>"
    both = 'const cases = ["tray.normal", "tray.menu"].map(id =>'
    replace(shell, before, both)
    replace(shell, "if (byId[t.from]) cases.push", "if (false) cases.push")
    rows = expected_rows("shell", plan, hover)["test_shellHover"]
    expected = {"test_shellHover": {t: rows[t] for t in ("tray.normal", "tray.menu")}}

    def tray():
        return execute(root, build, "shell/tests/tst_shell.qml", expected)

    check(tray())
    replace(shell, both, 'const cases = ["tray.normal"].map(id =>')
    check(tray(), "test_shellHover(tray.menu): expected exactly one PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="button-mutations-") as directory:
        mutations(Path(directory), args.build_dir.resolve())
