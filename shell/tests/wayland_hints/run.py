# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""One private Pane session. Start with check.py, never on a desktop bus."""
import json
import os
from pathlib import Path
import re
import shlex
import signal
import subprocess
import sys
import time

import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from PIL import Image, ImageChops

import frame

compositor, shell, client, driver, out = map(Path, sys.argv[1:6])
edge, layout = sys.argv[6:]
bottom = edge == "bottom"
runtime = Path(os.environ["XDG_RUNTIME_DIR"])
if os.environ.get("WLR_BACKENDS") != "headless" or runtime != Path.home() or not runtime.name.startswith("hint-"):
    sys.exit("Use check.py to create the private test session")
processes = []
wayland = out / "wayland.log"
listener = out / "listener.log"
events = out / "focus-events.jsonl"
tray = out / "tray.log"
pidfile = runtime / "shell.pid"


def start(*args, **kwargs):
    process = subprocess.Popen(args, **kwargs)
    processes.append(process)
    return process


def wait_for(predicate, description):
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(.04)
    raise RuntimeError("Timed out waiting for " + description)


def interface(name):
    obj = bus.get_object("org.pane.Compositor", "/org/pane/Compositor/" + name)
    return dbus.Interface(obj, "org.pane.Compositor." + name)


def send(command):
    print(command, file=device.stdin, flush=True)
    if not device.stdout.readline().startswith("OK"):
        raise RuntimeError(command)


def move(x, y):
    send(f"MOVE {origin + x} {y}")


def click():
    send("BTN left 1")
    time.sleep(.03)
    send("BTN left 0")


def key():
    send("KEY 30 1")
    time.sleep(.03)
    send("KEY 30 0")


def capture(label):
    path = out / (label + ".png")
    subprocess.run(["grim", "-o", output, path], check=True, timeout=4)
    with Image.open(path) as image:
        assert image.size == (width, height), image.size
        return image.convert("RGB")


def hover(label, x, long_label=False, centers=()):
    print("Hover", label, x, row, flush=True)
    before = capture(label + "-before")
    offset = len(wayland.read_text())
    move(x, row)

    def rendered():
        trace = wayland.read_text()[offset:]
        match = re.search(r'(wl_surface#\d+), wl_output#\d+, 3, "pane-button-hint"', trace)
        return match and re.search(match[1] + r"\.attach\(wl_buffer#\d+.*?" + match[1] + r"\.commit\(\)", trace, re.S)

    wait_for(rendered, label + " committed hint")
    shown = capture(label)
    box = frame.geometry(wayland.read_text(), offset, output, bottom, height)
    content = frame.verify(before, shown, box, bottom, long_label)
    assert box[0] <= x < box[2], box
    for center in centers:
        # Avoid the button background (hover changes its color).
        icon = (center - 6, row - 6, center + 6, row + 6)
        assert not ImageChops.difference(before.crop(icon), shown.crop(icon)).getbbox(), (label, icon)
    print("Rendered", label, box, flush=True)
    return box, shown.crop(content), content


def away():
    move(width // 2, height // 2)
    time.sleep(.16)


def pass_through():
    # Freeze only this session's shell, never the compositor or underlying client.
    with listener.open("w") as log:
        probe = start("qml6", Path(__file__).with_name("Listener.qml"), stdout=log, stderr=log,
                      env=dict(os.environ, WAYLAND_DEBUG="1"))
    wait_for(lambda: re.search(r"wl_keyboard#\d+\.enter\(", listener.read_text()), "listener focus")
    time.sleep(.3)
    pid = int(pidfile.read_text())
    fd = os.pidfd_open(pid)
    try:
        assert Path(f"/proc/{pid}/exe").resolve() == shell.resolve()
        assert f"XDG_RUNTIME_DIR={runtime}".encode() in Path(f"/proc/{pid}/environ").read_bytes().split(b"\0")
        for index in range(2):
            key()
            box, shown, content = hover(f"pass-{index}", 110)
            key()
            offset = len(listener.read_text())
            try:
                signal.pidfd_send_signal(fd, signal.SIGSTOP)
                wait_for(lambda: "State:\tT" in Path(f"/proc/{pid}/status").read_text(), "test shell stop")
                move(110, (box[1] + box[3]) // 2)
                click()
                buttons = r"wl_pointer#\d+\.button\(\d+, \d+, 272, ([01])\)"
                wait_for(lambda: re.findall(buttons, listener.read_text()[offset:]) == ["1", "0"],
                         "underlying press and release while hint remains mapped")
                frozen = capture(f"frozen-{index}").crop(content)
                assert not ImageChops.difference(shown, frozen).getbbox()
            finally:
                signal.pidfd_send_signal(fd, signal.SIGCONT)
            away()
            key()
        wait_for(lambda: len(re.findall(r"wl_keyboard#\d+\.key\(", listener.read_text())) >= 12, "listener keys")
        trace = listener.read_text()
        assert len(re.findall(r"wl_keyboard#\d+\.enter\(", trace)) == 1
        assert not re.search(r"wl_keyboard#\d+\.leave\(", trace)
        assert re.findall(r"wl_keyboard#\d+\.key\(\d+, \d+, 30, ([01])\)", trace) == ["1", "0"] * 6
        assert re.findall(buttons, trace) == ["1", "0"] * 2
        print("PASS frozen input and keyboard", flush=True)
    finally:
        os.close(fd)
        probe.terminate()
        probe.wait(timeout=3)


def records():
    # The clients may be in the middle of fprintf; parse complete records only.
    return [json.loads(line) for line in events.read_text().split("\n")[:-1]]


def check_key(title):
    offset = len(records())
    key()
    wait_for(lambda: sum(e["event"] == "keyboard_key" for e in records()[offset:]) >= 2,
             "keyboard events for " + title)
    keys = [(e["title"], e["state"]) for e in records()[offset:] if e["event"] == "keyboard_key" and e["key"] == 30]
    assert keys == [(title, "pressed"), (title, "released")], keys
    focus = set()
    for event in records():
        if event["event"] == "keyboard_enter":
            focus.add(event["title"])
        elif event["event"] == "keyboard_leave":
            focus.discard(event["title"])
    assert focus == {title}, focus


def first_clicks():
    events.write_text("")
    for name in ("Alpha", "Beta"):
        app = "org.pane." + ("LongApplicationName" * 10 if name == "Alpha" else name)
        start(client, "--app-id", app, "--title", name, "--width", "340", "--height", "220", "--log", events)
        wait_for(lambda: any(e["event"] == "keyboard_enter" and e["title"] == name for e in records()), name)
        time.sleep(.2)
    icons = {"Orange": (248, 122, 70), "Green": (32, 204, 160)}
    locations = {"Alpha": 110, "Beta": 166}

    def find_icons():
        image = capture("icons")
        for name, color in icons.items():
            pixels = [x for x in range(width) if image.getpixel((x, row)) == color]
            if not pixels:
                return False
            locations[name] = pixels[len(pixels) // 2]
        return True

    wait_for(find_icons, "both status notifier icons")
    active = "Beta"
    for pair in (("Alpha", "Beta"), ("Orange", "Green")):
        for source in pair:
            for target in pair:
                label = source + "-" + target
                away()
                check_key(active)
                offset = len(records())
                protocol = len(wayland.read_text())
                calls = len(tray.read_text())
                hover(label, locations[source], source in ("Orange", "Alpha"),
                      (114, 170, locations["Orange"], locations["Green"]))
                check_key(active)
                assert not any(e["event"] in ("keyboard_enter", "keyboard_leave") for e in records()[offset:])
                if source != target:
                    move(locations[target], row)
                click()
                time.sleep(.25)
                if target not in icons:
                    active = target
                check_key(active)
                trace = wayland.read_text()
                requests = re.findall(r"(zwlr_foreign_toplevel_handle_v1#\d+)\.activate\(wl_seat", trace[protocol:])
                assert len(requests) == int(target not in icons), (label, requests)
                if requests:
                    assert f'{requests[0]}.title("{target}")' in trace
                surface = re.search(r'(wl_surface#\d+), wl_output#\d+, 3, "pane-button-hint"', trace[protocol:])[1]
                assert surface + ".attach(nil," in trace[protocol:] or surface + ".destroy()" in trace[protocol:]
                actions = tray.read_text()[calls:].splitlines()
                assert actions == ([target + " Activate"] if target in icons else []), (label, actions)
                if target in icons:
                    assert not any(e["event"] in ("keyboard_enter", "keyboard_leave") for e in records()[offset:])
                print("PASS", label, active, requests, actions, flush=True)
    for duration, action in ((.07, "Activate"), (1.1, "ContextMenu")):
        away()
        calls = len(tray.read_text())
        send(f"TDOWN 1 {origin + locations['Orange']} {row}")
        time.sleep(duration)
        send("TUP 1")
        time.sleep(.25)
        actions = tray.read_text()[calls:].splitlines()
        assert actions == ["Orange " + action], (duration, actions)
        check_key(active)
        print("PASS tray touch", duration, action, flush=True)


try:
    os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
    DBusGMainLoop(set_as_default=True)
    bus = dbus.SessionBus()
    portal = dbus.service.BusName("org.freedesktop.impl.portal.desktop.pane", bus)
    wrapper = runtime / "shell"
    wrapper.write_text('#!/bin/sh\necho $$ > "$XDG_RUNTIME_DIR/shell.pid"\nexport WAYLAND_DEBUG=1\nexec '
                       + shlex.quote(str(shell.resolve())) + ' "$@" >' + shlex.quote(str(wayland)) + " 2>&1\n")
    wrapper.chmod(0o700)
    os.environ["PANE_SHELL_EXECUTABLE"] = str(wrapper)
    with tray.open("w") as log:
        start(sys.executable, Path(__file__).with_name("services.py"), edge, stdout=log)
    wait_for(lambda: bus.name_has_owner("org.pane.Settings"), "settings")
    with (out / "compositor.log").open("w") as log:
        start(compositor, stdout=log, stderr=log)
    wait_for(lambda: (runtime / "wayland-0").is_socket(), "Wayland")
    os.environ["WAYLAND_DISPLAY"] = "wayland-0"
    wait_for(lambda: bus.name_has_owner("org.pane.Compositor"), "compositor")
    display = interface("Display")
    origin = 1280 if layout == "dual" else 0
    output = next(name for name in display.GetOutputs() if display.GetOutput(name)["x"] == origin)
    assert display.SetPrimary(output)
    if layout == "narrow":
        assert display.ApplyOutput(output, dbus.Dictionary({"width": 640, "height": 480}, signature="sv"))
    width, height = (640, 480) if layout == "narrow" else (1280, 720)
    row = height - 22 if bottom else 22
    remote = interface("RemoteInput")
    session, descriptor = remote.OpenEisSession(dbus.UInt32(7))
    fd = descriptor.take()
    device = start(driver, str(fd), pass_fds=(fd,), stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    os.close(fd)
    if not device.stdout.readline().startswith("READY"):
        raise RuntimeError("EIS input unavailable")
    wait_for(lambda: wayland.exists() and "pane-top-bar" in wayland.read_text(), "bar")
    away()
    if layout != "narrow":
        pass_through()
    first_clicks()
    send("QUIT")
    remote.CloseEisSession(session)
finally:
    for process in reversed(processes):
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                print("Timeout stopping", process.args[0], flush=True)
                process.kill()
                process.wait()
