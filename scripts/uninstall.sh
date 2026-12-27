#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Removes PaneCompositor installations from BOTH /opt/pane-compositor and
# /usr/local, along with SDDM Wayland session, xdg-desktop-portal, D-Bus
# activation service, and PAM registration files.
set -euo pipefail

DRY_RUN=0

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Options:
  --dry-run   Print what would be removed without deleting anything
  -h, --help  Show this help
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

SUDO=""
if [ "${DRY_RUN}" -eq 0 ] && [ "$(id -u)" -ne 0 ]; then
    if command -v sudo >/dev/null 2>&1; then
        SUDO="sudo"
    else
        echo "Root privileges are required to remove system-installed files." >&2
        exit 1
    fi
fi

remove_path() {
    local target="$1"
    if [ -e "${target}" ] || [ -L "${target}" ]; then
        if [ "${DRY_RUN}" -eq 1 ]; then
            echo "[dry-run] Would remove: ${target}"
        else
            echo "Removing: ${target}"
            ${SUDO} rm -rf -- "${target}"
        fi
    fi
}

# 1. Remove /opt installation completely.
remove_path "/opt/pane-compositor"

# 2. Remove /usr/local binaries installed by PaneCompositor.
for bin in \
    pane-compositor \
    pane-shell \
    pane-settings-daemon \
    pane-settings \
    pane-lockscreen \
    pane-polkit-agent \
    pane-portal \
    pane-osk \
    pane-compat/umbriel \
    pane-session
do
    remove_path "/usr/local/bin/${bin}"
done

# 3. Remove SDDM Wayland session registration and Pane's default applications list.
remove_path "/usr/local/share/applications/pane-settings.desktop"
remove_path "/usr/share/applications/pane-settings.desktop"
remove_path "/usr/local/share/wayland-sessions/pane-compositor.desktop"
remove_path "/usr/share/wayland-sessions/pane-compositor.desktop"
remove_path "/usr/local/share/applications/pane-mimeapps.list"

remove_path "/usr/local/lib/systemd/user/pane-session.target"

remove_path "/usr/local/share/pane/xdg/menus/applications.menu"

# 4. Remove xdg-desktop-portal and D-Bus service files.
remove_path "/usr/local/share/xdg-desktop-portal/pane-portals.conf"
remove_path "/usr/local/share/xdg-desktop-portal/portals/pane.portal"
remove_path "/usr/local/share/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service"
remove_path "/usr/share/xdg-desktop-portal/pane-portals.conf"
remove_path "/usr/share/xdg-desktop-portal/portals/pane.portal"
remove_path "/usr/share/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service"

# 5. Remove PAM service files for pane-lockscreen.
remove_path "/etc/pam.d/pane-lockscreen"
remove_path "/usr/lib/pam.d/pane-lockscreen"

if [ "${DRY_RUN}" -eq 1 ]; then
    echo "Dry run complete. No files were deleted."
else
    echo "PaneCompositor has been uninstalled from /opt/pane-compositor, /usr/local, and SDDM."
fi
