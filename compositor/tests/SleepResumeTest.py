"""Run with python3 compositor/tests/SleepResumeTest.py build (requires dbus-python)."""

import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

import dbus


def wait_for(predicate, description):
    deadline = time.monotonic() + 5
    while not predicate():
        if time.monotonic() >= deadline:
            raise RuntimeError(description)
        time.sleep(0.05)


def prepare(bus, sleeping):
    message = dbus.lowlevel.SignalMessage(
        "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "PrepareForSleep"
    )
    message.append(sleeping, signature="b")
    bus.send_message(message)
    bus.flush()


def check(bus):
    service = "org.pane.Compositor"
    wait_for(lambda: bus.name_has_owner(service + ".Power") and bus.name_has_owner(service),
             "Compositor did not start")
    power = dbus.Interface(bus.get_object(service + ".Power", "/org/pane/Compositor/Power"),
                           service + ".Power")
    session = dbus.Interface(bus.get_object(service, "/org/pane/Compositor/Session"),
                             service + ".Session")
    session.SetLockAfterScreenOff(False, 0)
    if not power.SetScreenOff(True) or not power.GetScreenOff() or session.GetLocked():
        raise RuntimeError("Expected a blank, unlocked screen")
    prepare(bus, True)
    wait_for(session.GetLocked, "Sleep did not lock the session")
    prepare(bus, False)
    wait_for(lambda: not power.GetScreenOff(), "Resume left the screen off")
    if not session.GetLocked():
        raise RuntimeError("Resume unlocked the session")


def main(build):
    # Start an isolated bus without desktop service activation. Neither the
    # fake login1 signals nor the compositor can reach the host's session.
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, HOME=tmp, XDG_RUNTIME_DIR=tmp, XDG_DATA_DIRS=tmp,
                   XDG_DATA_HOME=tmp, WLR_BACKENDS="headless", WLR_RENDERER="pixman",
                   QT_QUICK_BACKEND="software", PANE_NO_SETTINGS_DAEMON="1")
        config = Path(tmp) / "bus.conf"
        config.write_text("""<busconfig>
            <type>session</type>
            <listen>unix:tmpdir=/tmp</listen>
            <auth>EXTERNAL</auth>
            <policy context="default">
                <allow send_destination="*"/>
                <allow receive_sender="*"/>
                <allow own="*"/>
            </policy>
        </busconfig>""")
        with subprocess.Popen(["dbus-daemon", f"--config-file={config}", "--nofork", "--print-address"],
                              stdout=subprocess.PIPE, text=True, env=env) as daemon:
            try:
                address = daemon.stdout.readline().strip()
                if not address:
                    raise RuntimeError("Private D-Bus failed to start")
                bus = dbus.bus.BusConnection(address)
                bus.request_name("org.freedesktop.login1")
                env.update(DBUS_SESSION_BUS_ADDRESS=address, DBUS_SYSTEM_BUS_ADDRESS=address)
                with subprocess.Popen([build / "pane-compositor"], env=env,
                                      start_new_session=True) as process:
                    try:
                        check(bus)
                    finally:
                        if process.poll() is None:
                            os.killpg(process.pid, signal.SIGTERM)
            finally:
                daemon.terminate()


if __name__ == "__main__":
    main(Path(sys.argv[1]))
