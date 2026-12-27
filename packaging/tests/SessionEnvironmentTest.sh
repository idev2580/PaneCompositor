#!/bin/sh
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Exercise the installed launcher without touching a running desktop.
set -eu
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
export HOME="$root" XDG_RUNTIME_DIR="$root" WLR_BACKENDS=headless
export XDG_CONFIG_HOME="$root/custom config" XDG_DATA_HOME="$root/data"
export XDG_CACHE_HOME="$root/cache" DBUS_SESSION_BUS_ADDRESS="unix:path=$root/unused"
export DESKTOP_SESSION=plasma KDE_FULL_SESSION=true KDE_SESSION_VERSION=6
export XDG_CURRENT_DESKTOP=KDE XDG_SESSION_DESKTOP=KDE XDG_MENU_PREFIX=plasma-
mkdir -p "$XDG_CONFIG_HOME" "$root/bin" "$root/xdg/menus" "$root/share/applications"
cp "$1/applications.menu" "$root/xdg/menus/"
cp "$1/pane-mimeapps.list" "$root/share/applications/"
sed -e "s|@PANE_INSTALL_FULL_BINDIR@|$root/bin|g" \
    -e "s|@PANE_SESSION_DATADIR@|$root/share|g" \
    -e "s|@PANE_SESSION_MENU_ROOT@|$root/xdg|g" \
    "$1/pane-session.in" > "$root/bin/pane-session"
cat > "$root/bin/pane-compositor" <<'PROBE'
#!/bin/sh
set -eu
test "$DESKTOP_SESSION" = pane-compositor
test -z "${KDE_FULL_SESSION:-}"
test -z "${KDE_SESSION_VERSION:-}"
test "$XDG_SESSION_DESKTOP" = Pane
test "$XDG_CURRENT_DESKTOP" = Pane
test "$XDG_MENU_PREFIX" = ""
test "$XDG_CONFIG_HOME" = "$HOME/custom config"
test "$XDG_DATA_HOME" = "$HOME/data"
test "$XDG_DATA_DIRS" = "$1"
test "$XDG_CONFIG_DIRS" = "$2"
test ! -e "$XDG_CONFIG_HOME/kiorc"
if [ "$3" = fallback ] && command -v kbuildsycoca6 >/dev/null; then
    kbuildsycoca6 --menutest > "$HOME/menu"
    grep -Fq pane-session-test.desktop "$HOME/menu"
fi
PROBE
chmod +x "$root/bin/pane-compositor"
cat > "$root/share/applications/pane-session-test.desktop" <<'APP'
[Desktop Entry]
Type=Application
Name=Pane Test
Exec=/bin/true
Categories=Utility;
APP
unset XDG_CONFIG_DIRS XDG_DATA_DIRS
sh "$root/bin/pane-session" "$root/share:/usr/local/share:/usr/share" "/etc/xdg:$root/xdg" default
export XDG_CONFIG_DIRS="$root/empty" XDG_DATA_DIRS="$root/custom data"
sh "$root/bin/pane-session" "$root/custom data:$root/share:/usr/local/share:/usr/share" "$root/empty:$root/xdg" fallback
export XDG_CONFIG_DIRS="$root/custom:$root/xdg" XDG_DATA_DIRS="/usr/share:$root/share:/usr/local/share"
sh "$root/bin/pane-session" "$XDG_DATA_DIRS" "$XDG_CONFIG_DIRS" existing
