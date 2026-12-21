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


def check(bus, log):
    service = "org.pane.Compositor"
    wait_for(lambda: bus.name_has_owner(service + ".Power") and bus.name_has_owner(service),
             "Compositor did not start")
    power = dbus.Interface(bus.get_object(service + ".Power", "/org/pane/Compositor/Power"),
                           service + ".Power")
    session = dbus.Interface(bus.get_object(service, "/org/pane/Compositor/Session"),
                             service + ".Session")
    # Pause an armed idle timer and change its delay while paused.
    power.SetScreenOffTimeout(1)
    session.SetIdlePolicy(True, 0, True)
    time.sleep(1.3)
    if power.GetScreenOff() or session.GetLocked():
        raise RuntimeError("Pause did not cancel automatic screen off")
    power.SetScreenOffTimeout(2)
    power.SetScreenOffTimeout(1)
    time.sleep(1.3)
    if power.GetScreenOff() or power.GetScreenOffTimeout() != 1:
        raise RuntimeError("Timeout update bypassed pause or lost the delay")
    session.SetIdlePolicy(False, 0, False)
    time.sleep(0.3)
    if power.GetScreenOff():
        raise RuntimeError("Unpausing did not restart the full idle period")
    wait_for(power.GetScreenOff, "Automatic screen off did not resume")
    power.SetScreenOffTimeout(0)
    power.SetScreenOff(False)

    # Pause while both timers are armed, then change the suspend timeout.
    # Headless runs log the suspend request without sleeping the real seat.
    suspend = "without input: suspending system"
    session.SetIdlePolicy(True, 2, False)
    power.SetAutoSuspendTimeout(2)
    power.SetScreenOff(True)
    session.SetIdlePolicy(True, 1, True)
    power.SetAutoSuspendTimeout(1)
    time.sleep(1.3)
    if session.GetLocked() or suspend in log.read_text() or not power.GetScreenOff():
        raise RuntimeError("Pause must allow manual blanking but prevent lock and suspend")
    if power.GetAutoSuspendTimeout() != 1:
        raise RuntimeError("Pause overwrote the configured suspend delay")
    session.SetIdlePolicy(False, 0, False)
    wait_for(lambda: suspend in log.read_text(), "Suspend did not resume after unpausing")
    power.SetScreenOff(False)
    session.SetIdlePolicy(True, 0, True)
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
                log = Path(tmp) / "compositor.log"
                with log.open("w") as output, subprocess.Popen(
                        [build / "pane-compositor"], env=env, stderr=output,
                        start_new_session=True) as process:
                    try:
                        check(bus, log)
                    except Exception:
                        print(log.read_text(), file=sys.stderr)
                        raise
                    finally:
                        if process.poll() is None:
                            os.killpg(process.pid, signal.SIGTERM)
            finally:
                daemon.terminate()


if __name__ == "__main__":
    main(Path(sys.argv[1]))
