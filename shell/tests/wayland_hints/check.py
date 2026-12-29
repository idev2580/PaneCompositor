# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Usage: python3 check.py compositor shell focus-client focus-input [evidence-dir]."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

try:
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    from gi.repository import GLib
    from PIL import Image, ImageChops
except ImportError as error:
    print(error)
    sys.exit(77)

for tool in ("dbus-run-session", "grim", "qml6"):
    if not shutil.which(tool):
        print("Missing:", tool)
        sys.exit(77)

if not __debug__ or os.getenv("PYTHONOPTIMIZE"):
    sys.exit("This regression requires Python assertions")

for edge in ("top", "bottom"):
    for layout in ("single", "dual", "narrow"):
        with tempfile.TemporaryDirectory(prefix="hint-") as directory:
            runtime = Path(directory)
            out = Path(sys.argv[5]).resolve() if len(sys.argv) > 5 else runtime
            case = out / f"{edge}-{layout}"
            case.mkdir(parents=True, exist_ok=True)
            env = os.environ.copy()
            for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "PANE_PORTAL_SYNC_ENV",
                        "DBUS_SESSION_BUS_ADDRESS", "DBUS_SYSTEM_BUS_ADDRESS"):
                env.pop(key, None)
            for key in ("HOME", "XDG_RUNTIME_DIR", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"):
                env[key] = directory
            env.update(WLR_BACKENDS="headless", WLR_RENDERER="pixman", PANE_TEST_INPUT="1",
                       WLR_HEADLESS_OUTPUTS="2" if layout == "dual" else "1",
                       PANE_NO_SETTINGS_DAEMON="1", PANE_PORTAL_EXECUTABLE="/bin/true",
                       PANE_OSK_EXECUTABLE="/bin/true", PANE_POLKIT_AGENT_EXECUTABLE="/bin/true",
                       QT_QPA_PLATFORM="wayland", QT_QUICK_BACKEND="software", LC_ALL="C.UTF-8")
            print("Starting", case, flush=True)
            subprocess.run(["dbus-run-session", "--", sys.executable, "-B", Path(__file__).with_name("run.py"),
                            *sys.argv[1:5], case, edge, layout], env=env, check=True)
