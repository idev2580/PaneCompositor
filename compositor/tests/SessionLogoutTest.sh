#!/bin/sh
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Run inside dbus-run-session. The shell executable is replaced with a probe
# which first calls Logout from a different PID, then from the shell PID.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export LC_ALL=C
export HOME="$tmp" XDG_RUNTIME_DIR="$tmp" XDG_DATA_HOME="$tmp" XDG_DATA_DIRS="$tmp"
export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"
export WLR_BACKENDS=headless WLR_RENDERER=pixman PANE_NO_SETTINGS_DAEMON=1
export PANE_SHELL_EXECUTABLE="$tmp/shell"
export PANE_OSK_EXECUTABLE=/bin/true PANE_PORTAL_EXECUTABLE=/bin/true
export PANE_POLKIT_AGENT_EXECUTABLE=/bin/true
unset DISPLAY WAYLAND_DISPLAY PANE_PORTAL_SYNC_ENV
cat > "$tmp/shell" <<'PROBE'
#!/bin/sh
set -eu
if [ -n "${PANE_TEST_OUTPUT_RECOVERY:-}" ]; then
    unset LD_PRELOAD
    while ! grep -q 'Scene commit recovered' "$HOME/log"; do sleep 0.02; done
fi
set -- busctl --user call org.pane.Compositor /org/pane/Compositor/Session org.pane.Compositor.Session Logout
if "$@" 2>"$HOME/denied"; then exit 1; fi
grep -Eq "Access denied|Logout requires the Pane shell" "$HOME/denied"
exec "$@"
PROBE
chmod +x "$tmp/shell"
if [ "$#" -eq 2 ]; then
    export PANE_TEST_OUTPUT_RECOVERY=1 WLR_HEADLESS_OUTPUTS=1
    export LD_PRELOAD="$2"
fi
if ! timeout -k 2s 10s "$1" >"$tmp/log" 2>&1 ||
    ! grep -q 'Pane shell requested logout' "$tmp/log" ||
    ! grep -q 'Pane compositor shutdown complete' "$tmp/log"; then
    cat "$tmp/log" >&2
    exit 1
fi
if [ "$#" -eq 2 ]; then
    for pattern in 'retry in 16 ms' 'retry in 32 ms' 'retry in 64 ms' \
            'Scene output detached before layer cleanup'; do
        grep -q "$pattern" "$tmp/log" || { cat "$tmp/log" >&2; exit 1; }
    done
fi
