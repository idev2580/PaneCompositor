#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""python3 compositor/tests/ElectronStartupTest.py build /path/to/electron (needs wtype)."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

APP = """
const {app, BrowserWindow} = require('electron')
app.whenReady().then(() => {
    const win = new BrowserWindow({width: 480, height: 300})
    win.once('ready-to-show', () => {
        console.log('ready')
        app.quit()
    })
    win.loadURL('data:text/html,<input autofocus>')
})
"""


def check(build, electron):
    runtime = Path(os.environ["XDG_RUNTIME_DIR"])
    os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
    app = runtime / "app.js"
    app.write_text(APP)
    with subprocess.Popen([build / "pane-compositor"]) as server:
        try:
            for _ in range(100):
                if (runtime / "wayland-0").is_socket():
                    break
                time.sleep(0.05)
            os.environ["WAYLAND_DISPLAY"] = "wayland-0"
            for _ in range(3):
                # wtype makes a temporary keyboard active and then destroys it.
                subprocess.run(["wtype", "a"], check=True, timeout=5)
                result = subprocess.run(
                    [electron, "--ozone-platform=wayland", "--disable-gpu", app],
                    env=dict(os.environ, WAYLAND_DEBUG="1"), timeout=15,
                    capture_output=True, text=True)
                assert result.returncode == 0 and "ready" in result.stdout, result.stderr[-1500:]
                maps = set()
                focused = False
                for device, event in re.findall(
                        r"wl_keyboard([#@]\d+)\.(keymap|enter|modifiers)\(", result.stderr):
                    if event == "keymap":
                        maps.add(device)
                    else:
                        assert device in maps, f"{event} before keymap on {device}"
                        focused |= event == "enter"
                assert focused, "Electron did not receive keyboard focus"
        finally:
            server.terminate()


if __name__ == "__main__":
    if sys.argv[-1] == "--private":
        check(Path(sys.argv[1]), sys.argv[2])
    else:
        with tempfile.TemporaryDirectory() as tmp:
            env = dict(os.environ, HOME=tmp, XDG_RUNTIME_DIR=tmp, XDG_CONFIG_HOME=tmp,
                       XDG_DATA_HOME=tmp, WLR_BACKENDS="headless", WLR_RENDERER="pixman",
                       PANE_TEST_INPUT="1", PANE_NO_SETTINGS_DAEMON="1",
                       PANE_SHELL_EXECUTABLE="/bin/true", PANE_OSK_EXECUTABLE="/bin/true",
                       PANE_PORTAL_EXECUTABLE="/bin/true", PANE_POLKIT_AGENT_EXECUTABLE="/bin/true")
            for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "PANE_PORTAL_SYNC_ENV"):
                env.pop(key, None)
            config = Path(tmp) / "bus.conf"
            config.write_text("""<busconfig>
                <type>session</type><listen>unix:tmpdir=/tmp</listen>
                <auth>EXTERNAL</auth>
                <policy context="default"><allow send_destination="*"/>
                    <allow receive_sender="*"/><allow own="*"/></policy>
                </busconfig>""")
            subprocess.run(["dbus-run-session", f"--config-file={config}", "--", sys.executable,
                            __file__, *sys.argv[1:], "--private"], env=env, check=True)
