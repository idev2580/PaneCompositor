#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""python3 compositor/tests/UmbrielTest.py build (needs wtype, busctl and grim -T)."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

CLI = Path(__file__).resolve().parents[2] / "packaging/umbriel"


def query(name):
    return json.loads(subprocess.check_output([CLI, name, "--json"], timeout=5))


def wait_for(predicate):
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(0.1)
    raise RuntimeError("Timed out waiting for Pane capture target")


def check(build):
    os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
    runtime = Path(os.environ["XDG_RUNTIME_DIR"])
    with subprocess.Popen([build / "pane-compositor"]) as compositor:
        try:
            wait_for(lambda: (runtime / "wayland-0").is_socket())
            os.environ["WAYLAND_DISPLAY"] = "wayland-0"
            wait_for(lambda: b"org.pane.Compositor " in subprocess.check_output(
                ["busctl", "--user", "list", "--no-pager"]))
            display = query("outputs")[0]
            assert display["logical_size"]["width"] > 0 and display["scale"] > 0
            with subprocess.Popen([build / "pane-settings"]) as settings:
                try:
                    def find(app):
                        return next((w for w in query("windows") if w["app_id"] == app), None)
                    window = wait_for(lambda: find("pane-settings"))
                    assert not find("pane-shell")
                    subprocess.run(["wtype", "-k", "Super_L"], check=True)
                    panel = wait_for(lambda: find("pane-shell"))
                    assert panel["active"] and panel["w"] > 0 and panel["h"] > 0
                    for target in (panel, window):
                        image = subprocess.check_output(["grim", "-T", target["id"], "-"], timeout=4)
                        assert image.startswith(b"\x89PNG")
                    subprocess.run(["wtype", "-k", "Escape"], check=True)
                    wait_for(lambda: not find("pane-shell"))
                    focus = [CLI, "msg", "window-focus"]
                    assert subprocess.run(focus + [panel["id"]]).returncode != 0
                    subprocess.run(focus + [window["id"]], check=True)
                    wait_for(lambda: find("pane-settings")["active"])
                finally:
                    settings.terminate()
        finally:
            compositor.terminate()


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[2] == "--private":
        check(Path(sys.argv[1]))
    else:
        with tempfile.TemporaryDirectory() as tmp:
            env = dict(os.environ, HOME=tmp, XDG_RUNTIME_DIR=tmp, XDG_DATA_HOME=tmp,
                       XDG_CONFIG_HOME=tmp, WLR_BACKENDS="headless", WLR_RENDERER="pixman",
                       QT_QUICK_BACKEND="software", QT_QPA_PLATFORM="wayland", PANE_TEST_INPUT="1",
                       PANE_NO_SETTINGS_DAEMON="1", PANE_OSK_EXECUTABLE="/bin/true",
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
            subprocess.run(["dbus-run-session", f"--config-file={config}", "--", sys.executable, __file__,
                            sys.argv[1], "--private"], env=env, check=True)
