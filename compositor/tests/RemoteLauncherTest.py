#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Exercise the compositor's remote keyboard on an isolated Wayland seat."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import dbus
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib


def probe():
    DBusGMainLoop(set_as_default=True)
    bus = dbus.SessionBus()
    bus.request_name("org.freedesktop.impl.portal.desktop.pane")
    loop = GLib.MainLoop()
    toggles = []

    def toggle():
        toggles.append(True)
        if len(toggles) == 2:
            loop.quit()

    bus.add_signal_receiver(toggle, "ToggleLauncher", "org.pane.Compositor.Shell")
    remote = dbus.Interface(bus.get_object("org.pane.Compositor",
        "/org/pane/Compositor/RemoteInput"), "org.pane.Compositor.RemoteInput")
    session, fd = remote.OpenEisSession(1)
    for method, key in [(remote.NotifyKeyboardKeycode, 125),
                        (remote.NotifyKeyboardKeysym, 0xffeb)]:
        for state in (1, 0):
            if not method(session, key, state):
                raise RuntimeError("Remote key rejected")
    GLib.timeout_add(1500, loop.quit)
    loop.run()
    remote.CloseEisSession(session)
    Path(os.environ["HOME"], "toggles").write_text(str(len(toggles)))
    bus.get_object("org.pane.Compositor", "/org/pane/Compositor/Session").Logout(
        dbus_interface="org.pane.Compositor.Session")


def run(compositor):
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, HOME=tmp, XDG_RUNTIME_DIR=tmp, XDG_DATA_DIRS=tmp,
                   XDG_DATA_HOME=tmp, WLR_BACKENDS="headless", WLR_RENDERER="pixman",
                   PANE_NO_SETTINGS_DAEMON="1", PANE_TEST_INPUT="1",
                   PANE_PORTAL_EXECUTABLE="/bin/true", PANE_OSK_EXECUTABLE="/bin/true",
                   PANE_POLKIT_AGENT_EXECUTABLE="/bin/true",
                   PANE_SHELL_EXECUTABLE=str(Path(__file__).resolve()))
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "PANE_PORTAL_SYNC_ENV"):
            env.pop(key, None)
        subprocess.run(["dbus-run-session", "--", "sh", "-c",
                        'export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"; exec timeout -k 2 8 "$1"',
                        "sh", compositor], env=env, check=True)
        count = Path(tmp, "toggles").read_text()
        if count != "2":
            raise RuntimeError(f"Expected two launcher toggles, received {count}")


if __name__ == "__main__":
    if len(sys.argv) == 2:
        run(sys.argv[1])
    elif os.environ.get("PANE_SHELL_EXECUTABLE") == str(Path(__file__).resolve()):
        probe()
