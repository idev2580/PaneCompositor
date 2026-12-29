# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Run under dbus-run-session. Optional last argument keeps screenshots and protocol logs."""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

try:
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    from gi.repository import GLib
    from PIL import Image
except ImportError as error:
    print(error)
    sys.exit(77)
if not shutil.which("grim"):
    sys.exit(77)

compositor, shell, client, driver = map(os.path.abspath, sys.argv[1:5])
processes = []


def start(*args, **kwargs):
    process = subprocess.Popen(args, **kwargs)
    processes.append(process)
    return process


def wait_for(predicate, description):
    for _ in range(200):
        if predicate():
            return
        time.sleep(.05)
    raise RuntimeError("Timed out waiting for " + description)


def run(runtime, out):
    out.mkdir(exist_ok=True)
    events = out / "focus-events.jsonl"
    events.write_text("")
    wrapper = runtime / "shell"
    wrapper.write_text("#!/bin/sh\nexport WAYLAND_DEBUG=1\nexec " + shlex.quote(shell)
                       + ' "$@" >' + shlex.quote(str(out / "wayland.log")) + " 2>&1\n")
    wrapper.chmod(0o700)
    for name in ("DISPLAY", "WAYLAND_DISPLAY", "PANE_PORTAL_SYNC_ENV"):
        os.environ.pop(name, None)
    os.environ.update(HOME=str(runtime), XDG_RUNTIME_DIR=str(runtime), XDG_DATA_HOME=str(runtime),
                      XDG_CONFIG_HOME=str(runtime), XDG_CACHE_HOME=str(runtime),
                      DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"],
                      WLR_BACKENDS="headless", WLR_RENDERER="pixman", PANE_TEST_INPUT="1",
                      PANE_NO_SETTINGS_DAEMON="1", PANE_SHELL_EXECUTABLE=str(wrapper),
                      PANE_PORTAL_EXECUTABLE="/bin/true", PANE_OSK_EXECUTABLE="/bin/true",
                      PANE_POLKIT_AGENT_EXECUTABLE="/bin/true")
    DBusGMainLoop(set_as_default=True)
    bus = dbus.SessionBus()
    portal = dbus.service.BusName("org.freedesktop.impl.portal.desktop.pane", bus)
    start(sys.executable, Path(__file__).with_name("settings.py"))
    wait_for(lambda: bus.name_has_owner("org.pane.Settings"), "mock settings")
    with (out / "compositor.log").open("w") as log:
        start(compositor, stdout=log, stderr=log)
    wait_for(lambda: (runtime / "wayland-0").is_socket(), "Wayland")
    os.environ["WAYLAND_DISPLAY"] = "wayland-0"
    wait_for(lambda: bus.name_has_owner("org.pane.Compositor"), "compositor")

    def interface(name):
        return dbus.Interface(bus.get_object("org.pane.Compositor", "/org/pane/Compositor/" + name),
                              "org.pane.Compositor." + name)

    remote = interface("RemoteInput")
    session, descriptor = remote.OpenEisSession(dbus.UInt32(7))
    fd = descriptor.take()
    device = start(driver, str(fd), pass_fds=(fd,), stdin=subprocess.PIPE,
                   stdout=subprocess.PIPE, text=True)
    os.close(fd)
    if not device.stdout.readline().startswith("READY"):
        raise RuntimeError("EIS input unavailable")
    interface("Shortcuts").SetOverrides({"window.focus_next": ["Alt+Tab"]})
    time.sleep(1.5)

    def send(command):
        print(time.monotonic_ns() // 1000000, command, flush=True)
        print(command, file=device.stdin, flush=True)
        if not device.stdout.readline().startswith("OK"):
            raise RuntimeError(command)

    def key(code):
        send(f"KEY {code} 1")
        time.sleep(.03)
        send(f"KEY {code} 0")

    def alt_tab():
        send("KEY 56 1")
        key(15)
        send("KEY 56 0")

    def click(x, y=22):
        send(f"MOVE {x} {y}")
        time.sleep(.02)
        send("BTN left 1")
        time.sleep(.03)
        send("BTN left 0")

    def tap(x, y=22):
        send(f"TDOWN 1 {x} {y}")
        time.sleep(.07)
        send("TUP 1")

    def read():
        return [json.loads(line) for line in events.read_text().splitlines()]

    failures = []
    apps = ["Alpha", "Beta", "Gamma"]
    # Sample the empty margin inside each button, outside the icon. The
    # dark purple theme has different colors for hover and active+hover.
    accents = {(124, 58, 237), (109, 40, 217)}

    wayland = out / "wayland.log"

    def check(label, action, expected, requests=0):
        start_byte = wayland.stat().st_size
        offset = len(read())
        action()
        time.sleep(.3)
        key(30)
        time.sleep(.15)
        records = read()
        keys = [(e["title"], e["state"]) for e in records[offset:]
                if e["event"] == "keyboard_key" and e["key"] == 30]
        focus = set()
        for e in records:
            if e["event"] == "keyboard_enter":
                focus.add(e["title"])
            elif e["event"] == "keyboard_leave":
                focus.discard(e["title"])
        path = out / (label + ".png")
        subprocess.run(["grim", path], check=True)
        with Image.open(path) as image:
            colors = [image.getpixel((x, 22))[:3] for x in (90, 146, 202)]
        visible = apps[1:] if label in ("closed", "remaining", "beta_popup", "popup_minimize") else apps
        active = [app for app, color in zip(visible, colors) if color in accents]
        wanted = [(expected, "pressed"), (expected, "released")] if expected else []
        ok = keys == wanted and active == ([expected.split()[0]] if expected else [])
        with wayland.open("rb") as log:
            log.seek(start_byte)
            protocol = log.read()
        activations = protocol.count(b".activate(wl_seat")
        ok &= activations == requests
        if label == "direct_touch":
            ok &= [e["event"] for e in records[offset:] if e["event"].startswith("touch_")
                   and e["title"] == expected] == ["touch_down", "touch_up"]
        if label == "rapid":
            entered = sorted((e["serial"], e["title"]) for e in records[offset:]
                             if e["event"] == "keyboard_enter")
            ok &= [title for _, title in entered] == ["Alpha 1", "Gamma 1", "Beta 1", "Gamma 2", "Alpha 1"]
        # A disconnected client cannot receive a leave.
        if label == "closed":
            ok &= b".closed()" in protocol
        if visible != apps:
            focus.discard("Alpha 1")
        ok &= focus == ({expected} if expected else set())
        print("PASS" if ok else "FAIL", label, expected, focus, keys, colors, active, "activate", activations, flush=True)
        if not ok:
            failures.append(label)

    def create(title, width, color):
        start(client, "--app-id", "app." + title.split()[0].lower(), "--title", title,
              "--width", str(width), "--height", "220", "--color", color, "--log", events)

    for title, width, color in [("Alpha 1",600,"2266bb"), ("Beta 1",450,"cc5522"),
                                ("Beta 2",340,"22aa55"), ("Beta 3",340,"9933aa"),
                                ("Gamma 1",340,"22aaaa"), ("Gamma 2",340,"ccaa22")]:
        check("create_" + title.replace(" ", ""), lambda: create(title, width, color), title)
    check("direct_click", lambda: click(440,360), "Beta 1")
    check("direct_touch", lambda: tap(380,360), "Alpha 1")
    check("alt_tab", alt_tab, "Beta 1")
    for mode, select in [("mouse",click), ("touch",tap)]:
        send("MOVE 700 350")
        for x, app, sequence in [(110,"Alpha","111"), (222,"Gamma","121" if mode=="mouse" else "212"),
                                 (166,"Beta","2312" if mode=="mouse" else "3123")]:
            for i, number in enumerate(sequence):
                check(f"{mode}_{app}_{i}", lambda: select(x), app + " " + number, requests=1)
    check("rapid", lambda: [click(x) for x in (110,222,166,222,110)], "Alpha 1", requests=5)
    check("minimize", lambda: key(60), None)
    check("restore", lambda: click(110), "Alpha 1", requests=1)
    check("grab", lambda: key(62), "Alpha 1")
    check("grab_alt", alt_tab, "Alpha 1")
    check("grab_repeat", alt_tab, "Alpha 1")
    check("closed", lambda: key(61), None)
    check("remaining", alt_tab, "Beta 1")
    check("beta_popup", lambda: key(62), "Beta 1")
    check("popup_minimize", lambda: key(60), None)
    send("QUIT")
    print("Closing EIS session", flush=True)
    remote.CloseEisSession(session)
    print("EIS session closed", flush=True)
    if failures:
        raise AssertionError(failures)


with tempfile.TemporaryDirectory(prefix="pane-focus-", ignore_cleanup_errors=True) as tmp:
    try:
        run(Path(tmp), Path(sys.argv[5]).resolve() if len(sys.argv) > 5 else Path(tmp))
    finally:
        for process in reversed(processes):
            print("Stopping", Path(process.args[0]).name, process.pid, flush=True)
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    print("Termination timed out; killing", process.pid, flush=True)
                    process.kill()
                    process.wait()
            print("Exited", process.pid, process.returncode, flush=True)
print("Focus test cleanup complete", flush=True)
