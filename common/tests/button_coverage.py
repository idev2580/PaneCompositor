#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Check product QML against reviewed declarations and UI test case IDs.

Use --build-dir with the matching UI test binaries. --static and --list
provide source diagnostics only. See docs/design/ButtonCoverage.md.
"""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import sys


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
INVENTORY = HERE / "button_inventory.json"
AREAS = {"ClickArea", "MouseArea", "TapHandler", "PointHandler", "MultiPointTouchArea",
         "DragHandler", "PointerHandler"}
CONTROLS = AREAS | set("""
    Action CheckBox CheckDelegate Chip ComboBox DelayButton DialogButtonBox
    ItemDelegate Menu MenuItem MenuBarItem RadioDelegate RoundButton SpinBox
    SwipeDelegate Switch SwitchDelegate TabButton ToolButton TreeViewDelegate
""".split())
# Composite controls whose instances have distinct actions or models despite
# inheriting a layout rather than AbstractButton. Check the inner buttons too.
COMPOSITES = {"ConnectivityTile", "DeviceSlider", "WifiPasswordBox", "ApplicationPicker",
              "IpSettings", "SoundDeviceList", "DetailTitle", "MonitorCanvas", "MonitorForm"}
HANDLER = re.compile(r"on(?:Clicked|DoubleClicked|Tapped|SingleTapped|DoubleTapped|"
                     r"LongPressed|PressAndHold|Pressed|Released|ContextRequested|PressAction)")

# Tokenize instead of counting lines: strings/comments can contain sample QML,
# and handlers can contain nested JavaScript blocks. Keep literals for test IDs.
TOKEN = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|"""
                   r"""`(?:\\.|[^`\\])*`|[\w$]+|[^\s]""", re.S)


def tokenize(path):
    return [t for t in TOKEN.findall(path.read_text(encoding="utf-8"))
            if not t.startswith(("//", "/*"))]


@dataclass
class Object:
    kind: str
    role: str
    owner: str
    direct: list = field(default_factory=list)
    has_area: bool = False

    def bindings(self):
        for i, token in enumerate(self.direct[:-2]):
            if self.direct[i + 1] != ":" or self.direct[max(0, i-2):i] == ["Keys", "."]:
                continue
            end = i + 3
            if self.direct[i + 2] == "(" and ")" in self.direct[end:]:
                end = self.direct.index(")", end) + 1
            while end + 1 < len(self.direct) and self.direct[end] in (".", "+", "|"):
                end += 2
            value = "".join(self.direct[i + 2:end])
            if token == "role" and self.direct[i-2:i] == ["Accessible", "."]:
                token = "Accessible.role"
            yield token, value

    def signature(self):
        fields = [self.role] if self.role else []
        for key, value in self.bindings():
            if key in ("id", "objectName", "buttonRole", "mode", "standardButtons",
                       "key", "prefix", "singleType", "Accessible.role"):
                fields.append(f"{key}={value}")
            elif HANDLER.fullmatch(key) or key in ("onTriggered", "onToggled", "onRemoved",
                                                   "onPressedChanged"):
                fields.append(key)
        # Different unnamed siblings can have the same type and handler.
        # Keep literal labels so swapping e.g. Stop and Close is observable.
        if not any(field.startswith("objectName=") for field in fields):
            for i, key in enumerate(self.direct[:-2]):
                if key in ("text", "name") and self.direct[i + 1] == ":":
                    start = i + 2
                    if self.direct[start:start + 2] == ["qsTr", "("]:
                        start += 2
                    if start < len(self.direct) and self.direct[start].startswith(('"', "'")):
                        fields.append(key + "=" + self.direct[start])
        return " ".join(fields) or self.kind


def objects(path):
    """Retain direct properties only; nested handlers belong to their own item."""
    stack = []
    result = []
    tokens = tokenize(path)
    for i, token in enumerate(tokens):
        if token == "{":
            if stack and stack[-1]:
                stack[-1].direct.append("{")
            kind = tokens[i - 1]
            start = i - 1
            while start >= 2 and tokens[start - 1] == ".":
                start -= 2
            role = owner = ""
            if not stack:
                role, owner = "root", path.stem
            elif start >= 2 and tokens[start - 1] == ":":
                role = tokens[start - 2]
                if start >= 3 and tokens[start - 3] == "component":
                    owner, role = role, "component:" + role
            obj = None
            if kind[0].isupper() and kind.isidentifier():
                obj = Object(kind, role, owner)
                result.append(obj)
                if stack and stack[-1] and kind in AREAS:
                    stack[-1].has_area = True
            stack.append(obj)
        elif token == "}":
            if not stack:
                raise ValueError(f"{path}: unexpected closing brace")
            stack.pop()
        elif stack and stack[-1]:
            stack[-1].direct.append(token)
    if stack or not result:
        raise ValueError(f"{path}: cannot identify balanced QML objects")
    return result


def product_files(root):
    # Only product ui trees, never prompts, snapshots, CMake output or fixtures.
    for ui in sorted(root.glob("*/ui")):
        if ui.parent.name.startswith(("build", "cmake-build", ".")) or ui.parent.name in {
                "prompts", "tests", "docs", "vendor", "third_party"}:
            continue
        if ui.is_symlink() or ui.parent.is_symlink():
            continue
        for path in sorted(ui.rglob("*.qml")):
            if not path.is_symlink() and not set(path.relative_to(ui).parts) & {
                    "generated", "CMakeFiles", ".qt", ".rcc", "tests"}:
                yield path


def discover(root):
    sources = {path: objects(path) for path in product_files(root)}
    kinds = CONTROLS | COMPOSITES

    def candidate(obj):
        return (obj.kind in kinds or obj.kind.endswith(("Button", "Delegate"))
                or any(HANDLER.fullmatch(key) or key == "standardButtons"
                       or (key == "Accessible.role" and value.endswith(".Button"))
                       for key, value in obj.bindings()))

    # Resolve chains such as FavoriteTile -> AppTile -> Button independent of
    # file order. Inline components have names too (PasswordPad.Key).
    while True:
        derived = {obj.owner for source in sources.values() for obj in source
                   if obj.owner and (candidate(obj) or obj.has_area)}
        if derived <= kinds:
            break
        kinds.update(derived)

    inventory = {}
    for path, source in sources.items():
        counts = Counter()
        rows = {}
        for obj in source:
            if not candidate(obj) and not (obj.owner and obj.has_area):
                continue
            counts[obj.kind] += 1
            key = f"{path.stem}.{obj.kind}.{counts[obj.kind]}"
            rows[key] = obj.signature()
        if rows:
            inventory[path.relative_to(root).as_posix()] = rows
    return inventory


def unique(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate inventory key: {key}")
        result[key] = value
    return result


def test_functions(path):
    """Index QML Quick Test functions and inline C++ Qt Test slots/helpers."""
    tokens = tokenize(path)
    functions = defaultdict(list)
    tests = set()
    slots = False
    for i in range(2, len(tokens)):
        if tokens[i] == ":" and tokens[i - 1] in ("public", "private", "protected", "Q_SLOTS", "slots"):
            slots = tokens[i - 1] in ("Q_SLOTS", "slots") and tokens[i - 2] == "private"
        if tokens[i] != "(" or tokens[i - 2] not in ("function", "void", "auto", "bool"):
            continue
        name = tokens[i - 1]
        end = tokens.index(")", i)
        if tokens[end + 1:end + 2] != ["{"]:
            continue
        depth = 1
        for j in range(end + 2, len(tokens)):
            depth += (tokens[j] == "{") - (tokens[j] == "}")
            if not depth:
                functions[name].extend(tokens[end + 2:j])
                if (name.startswith("test_") if path.suffix == ".qml" else slots):
                    tests.add(name)
                break
    if path.suffix == ".qml":
        for i, token in enumerate(tokens[:-1]):
            if token == "import" and tokens[i + 1].endswith(('.js"', ".js'")):
                helpers, _ = test_functions(path.parent / tokens[i + 1][1:-1])
                functions.update(helpers)
    return functions, tests


def test_cases(path, mappings, errors):
    functions, tests = test_functions(path)
    operations = defaultdict(set)
    # "test_button+test_tap" requires both to exercise the same data rows.
    cases = defaultdict(dict)
    for group, rows in mappings.items():
        for name in group.split("+"):
            cases[name].update(rows)
    for missing in cases.keys() - tests:
        errors.append(f"{path}: missing runtime test {missing}")
    for name in sorted(tests):
        if name.endswith("_data"):
            continue
        pending = [name, name + "_data"]
        seen = set()
        calls = set()
        ids = set()
        tokens = set()
        data = set()
        while pending:
            current = pending.pop()
            if current in seen:
                continue
            seen.add(current)
            body = functions.get(current, [])
            is_data = current == name + "_data" or current in data
            for i, token in enumerate(body):
                tokens.add(token.strip("\"'"))
                if is_data:
                    tokens.add("data:" + token.strip("\"'"))
                    # ButtonChecks.rows splits a page's control names on spaces.
                    if token.startswith(("'", '"')):
                        tokens.update("data:" + part for part in token[1:-1].split())
                if token == "(" and i:
                    call = body[i - 1]
                    calls.add(call)
                    if call in functions and (i < 2 or body[i - 2] != "function"):
                        if is_data:
                            data.add(call)
                        pending.append(call)
        for key, selectors in cases.get(name, {}).items():
            if not isinstance(selectors, list) or not selectors:
                errors.append(f"{path}:{name}: no selectors for {key}")
                continue
            # A hint ID is expected data, not evidence that a row ran.
            # Validate the manifest below; button_runtime checks execution.
            source_tokens = {s for s in selectors if not s.startswith("hint:")}
            if len(source_tokens) != len(set(selectors)):
                source_tokens.update(("data:hoverExpectations", "data:targets", "data:cases"))
            if missing := source_tokens - tokens:
                errors.append(f"{path}:{name}: missing {key} selectors: {sorted(missing)}")
            else:
                ids.add(key)
        if not ids:
            continue
        if not calls & {"compare", "verify", "tryCompare", "tryVerify", "QCOMPARE", "QVERIFY"}:
            errors.append(f"{path}:{name}: no assertion")
        if not calls & {"mouseClick", "mousePress", "touchEvent", "mouseDrag"}:
            errors.append(f"{path}:{name}: no input")
        for key in ids:
            operations[key].update(calls)
            if "RightButton" in tokens:
                operations[key].add("RightButton")

    # Separate named tests may cover mouse and touch for the same declaration.
    required = ({"mouseClick", "mousePress"}, {"touchEvent"}, {"press"}, {"release"},
                {"qWait", "wait"}, {"RightButton"})
    for key, calls in operations.items():
        if ".DragHandler." in key:
            required_drag = {"mouseDrag", "touchEvent", "press", "move", "release"}
            if not required_drag <= calls:
                errors.append(f"{path}:{key}: missing drag operations {sorted(required_drag - calls)}")
            else:
                yield key
            continue
        absent = ["/".join(sorted(group)) for group in required if not group & calls]
        if absent:
            errors.append(f"{path}:{key}: missing test operations: {', '.join(absent)}")
        else:
            yield key


def check(expected, actual, root, runtime):
    errors = []
    by_module = defaultdict(set)
    for source in sorted(expected.keys() | actual.keys()):
        old, new = expected.get(source, {}), actual.get(source, {})
        if not old or not new:
            errors.append(f"{source}: missing or empty inventory/source")
        for key in sorted(old.keys() | new.keys()):
            if old.get(key) != new.get(key):
                errors.append(f"{source}:{key}: inventory={old.get(key)!r}, QML={new.get(key)!r}")
        module = source.split("/")[0]
        if by_module[module] & new.keys():
            errors.append(f"{source}: ambiguous test ID")
        by_module[module].update(new)
    if not by_module:
        errors.append("no product QML found")
    hover = json.loads((HERE / "hover_expectations.json").read_text(encoding="utf-8"))
    checked = set()
    for module, needed in by_module.items():
        tests = root / module / "tests"
        paths = list(tests.glob("tst_*.qml"))
        if module == "lockscreen":
            paths.append(tests / "LockScreenTest.cpp")
        found = set()
        hints = set()
        for path in paths:
            relative = path.relative_to(root).as_posix()
            checked.add(relative)
            mappings = runtime.get(relative, {})
            hints.update(selector[5:] for group in mappings.values() for row in group.values()
                         for selector in row if selector.startswith("hint:"))
            try:
                found.update(test_cases(path, mappings, errors))
            except (OSError, ValueError) as error:
                errors.append(f"{relative}: {error}")
        for label, diff in (("missing UI cases", needed - found), ("stale UI cases", found - needed)):
            if diff:
                errors.append(f"{module}: {label}: {', '.join(sorted(diff))}")
        expected_hints = {case["id"] for target in hover["targets"]
                          if target["source"].startswith(module + "/") for case in target["cases"]}
        if hints != expected_hints:
            errors.append(f"{module}: unmatched hover mappings: {sorted(hints ^ expected_hints)}")
    for missing in runtime.keys() - checked:
        errors.append(f"{missing}: stale runtime test file")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="print discovered source declarations")
    parser.add_argument("--static", action="store_true", help="source checks only, no UI execution")
    parser.add_argument("--build-dir", type=Path, default=os.getenv("PANE_BUTTON_BUILD_DIR", ROOT / "build"))
    args = parser.parse_args()
    actual = discover(ROOT)
    if args.list:
        print(json.dumps(actual, ensure_ascii=False, indent=2))
        return 0
    expected = json.loads(INVENTORY.read_text(encoding="utf-8"), object_pairs_hook=unique)
    errors = check(expected["sources"], actual, ROOT, expected["runtime"])
    print(f"{len(actual)} QML files, {sum(map(len, actual.values()))} declarations")
    if not args.static and not errors:
        sys.dont_write_bytecode = True
        from button_runtime import run
        errors.extend(run(ROOT, args.build_dir.resolve(), expected))
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
