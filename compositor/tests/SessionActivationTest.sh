#!/bin/sh
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Start a private bus with stale values and compare the actual environment
# passed to an activated process with the compositor's child environment.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" XDG_RUNTIME_DIR="$tmp" XDG_DATA_HOME="$tmp/data"
export XDG_DATA_DIRS="$tmp" XDG_CONFIG_HOME="$tmp/config" XDG_CONFIG_DIRS="$tmp/old"
export DESKTOP_SESSION=plasma KDE_FULL_SESSION=true KDE_SESSION_VERSION=6
export XDG_CURRENT_DESKTOP=KDE XDG_SESSION_DESKTOP=KDE XDG_MENU_PREFIX=plasma-
export WLR_BACKENDS=headless WLR_RENDERER=pixman PANE_PORTAL_SYNC_ENV=1
export PANE_NO_SETTINGS_DAEMON=1 PANE_SHELL_EXECUTABLE="$tmp/shell"
export PANE_OSK_EXECUTABLE=/bin/true PANE_PORTAL_EXECUTABLE=/bin/true
export PANE_POLKIT_AGENT_EXECUTABLE=/bin/true
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET
mkdir -p "$XDG_DATA_HOME/dbus-1/services"
cat > "$XDG_DATA_HOME/dbus-1/services/org.pane.TestEnvironment.service" <<SERVICE
[D-BUS Service]
Name=org.pane.TestEnvironment
Exec=$tmp/activated
SERVICE
cat > "$tmp/activated" <<'PROBE'
#!/bin/sh
printf '%s\n' "$WAYLAND_DISPLAY" "$XDG_CURRENT_DESKTOP" "$XDG_SESSION_DESKTOP" \
    "$XDG_CONFIG_DIRS" "$XDG_MENU_PREFIX" "$DESKTOP_SESSION" "${KDE_FULL_SESSION:-}" \
    "${KDE_SESSION_VERSION:-}" "${XDG_CONFIG_HOME:-}" "$XDG_DATA_HOME" > "$HOME/result"
mv "$HOME/result" "$HOME/activated.env"
PROBE
cat > "$tmp/shell" <<'PROBE'
#!/bin/sh
set -eu
printf '%s\n' "$WAYLAND_DISPLAY" "$XDG_CURRENT_DESKTOP" "$XDG_SESSION_DESKTOP" \
    "$XDG_CONFIG_DIRS" "$XDG_MENU_PREFIX" "$DESKTOP_SESSION" "${KDE_FULL_SESSION:-}" \
    "${KDE_SESSION_VERSION:-}" "${XDG_CONFIG_HOME:-}" "$XDG_DATA_HOME" > "$HOME/direct.env"
dbus-send --session --type=method_call --dest=org.pane.TestEnvironment / org.freedesktop.DBus.Peer.Ping
while [ ! -f "$HOME/activated.env" ]; do sleep 0.05; done
exec busctl --user call org.pane.Compositor /org/pane/Compositor/Session org.pane.Compositor.Session Logout
PROBE
chmod +x "$tmp/shell" "$tmp/activated"
timeout 12 dbus-run-session -- env -u KDE_FULL_SESSION -u KDE_SESSION_VERSION -u XDG_CONFIG_HOME \
    DESKTOP_SESSION=pane-compositor XDG_CURRENT_DESKTOP=Pane XDG_SESSION_DESKTOP=Pane \
    XDG_MENU_PREFIX= XDG_CONFIG_DIRS="$tmp/new" "$1"
diff -u "$tmp/direct.env" "$tmp/activated.env"
