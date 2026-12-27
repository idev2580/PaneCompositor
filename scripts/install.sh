#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Installs prebuilt PaneCompositor binaries from a build directory (without
# invoking CMake or compiling) and registers the SDDM Wayland session,
# xdg-desktop-portal configuration, D-Bus activation service, and PAM service.
#
# Default prefix: /opt/pane-compositor (falls back to /usr/local if /opt cannot
# be used, or when --usr-local / --prefix /usr/local is given).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

PREFIX="/opt/pane-compositor"
EXPLICIT_PREFIX=0
BUILD_DIR="${REPO_ROOT}/build"
PAM_DIR="/etc/pam.d"
WAYLAND_SESSIONS_DIR="/usr/local/share/wayland-sessions"
APPLICATIONS_DIR="/usr/local/share/applications"
PORTAL_DATA_DIR="/usr/local/share/xdg-desktop-portal"
DBUS_SERVICES_DIR="/usr/local/share/dbus-1/services"
DESTDIR_PREFIX="${DESTDIR:-}"

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Installs already-built binaries from --build-dir without running CMake.

Options:
  --prefix <dir>       Install prefix (default: /opt/pane-compositor)
  --usr-local          Install into /usr/local instead of /opt/pane-compositor
  --build-dir <dir>    Directory containing built pane-* binaries (default: <repo>/build)
  --pam-dir <dir>      PAM service directory (default: /etc/pam.d)
  --destdir <dir>      Optional staging root directory (same as DESTDIR env var)
  -h, --help           Show this help
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            PREFIX="$2"
            EXPLICIT_PREFIX=1
            shift 2
            ;;
        --usr-local)
            PREFIX="/usr/local"
            EXPLICIT_PREFIX=1
            shift
            ;;
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --pam-dir)
            PAM_DIR="$2"
            shift 2
            ;;
        --destdir)
            DESTDIR_PREFIX="$2"
            shift 2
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

REQUIRED_BINS=(
    pane-compositor
    pane-shell
    pane-settings-daemon
    pane-settings
    pane-lockscreen
    pane-polkit-agent
    pane-portal
    pane-osk
)

MISSING=()
for bin in "${REQUIRED_BINS[@]}"; do
    if [ ! -x "${BUILD_DIR}/${bin}" ]; then
        MISSING+=("${BUILD_DIR}/${bin}")
    fi
done

if [ "${#MISSING[@]}" -gt 0 ]; then
    echo "Error: missing prebuilt executable(s) in ${BUILD_DIR}:" >&2
    for path in "${MISSING[@]}"; do
        echo "  - ${path}" >&2
    done
    echo "Build the project first or pass --build-dir <dir>." >&2
    exit 1
fi

SUDO=""
if [ -z "${DESTDIR_PREFIX}" ] && [ "$(id -u)" -ne 0 ]; then
    if command -v sudo >/dev/null 2>&1; then
        SUDO="sudo"
    else
        echo "Root privileges are required to install to ${PREFIX} and register with SDDM." >&2
        exit 1
    fi
fi

# Prefer /opt/pane-compositor; if /opt is missing or read-only and the user did
# not explicitly force a prefix, fall back to /usr/local.
if [ "${EXPLICIT_PREFIX}" -eq 0 ] && [ "${PREFIX}" = "/opt/pane-compositor" ]; then
    if ! ${SUDO} mkdir -p "${DESTDIR_PREFIX}${PREFIX}" 2>/dev/null; then
        echo "Warning: could not prepare /opt/pane-compositor; falling back to /usr/local" >&2
        PREFIX="/usr/local"
    fi
fi

BINDIR="${PREFIX}/bin"

TMPDIR="$(mktemp -d)"
trap 'rm -rf "${TMPDIR}"' EXIT

render_template() {
    local src="$1"
    local dst="$2"
    sed \
        -e "s|@PANE_INSTALL_FULL_BINDIR@|${BINDIR}|g" \
        -e "s|@PANE_SESSION_DATADIR@|${APPLICATIONS_DIR%/applications}|g" \
        -e "s|@PANE_SESSION_MENU_ROOT@|${PREFIX}/share/pane/xdg|g" \
        -e "s|@PANE_SESSION_EXEC@|${BINDIR}/pane-session|g" \
        -e "s|@PANE_COMPOSITOR_EXEC@|${BINDIR}/pane-compositor|g" \
        -e "s|@PANE_SETTINGS_DAEMON_EXEC@|${BINDIR}/pane-settings-daemon|g" \
        -e "s|@PANE_PORTAL_EXEC@|${BINDIR}/pane-portal|g" \
        "${src}" > "${dst}"
}

render_template "${REPO_ROOT}/packaging/pane-session.in" "${TMPDIR}/pane-session"
render_template "${REPO_ROOT}/packaging/pane-compositor.desktop.in" "${TMPDIR}/pane-compositor.desktop"
render_template \
    "${REPO_ROOT}/packaging/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service.in" \
    "${TMPDIR}/org.freedesktop.impl.portal.desktop.pane.service"

echo "==> Source build dir:         ${BUILD_DIR}"
echo "==> Target prefix:            ${DESTDIR_PREFIX}${PREFIX}"
echo "==> SDDM Wayland session dir: ${DESTDIR_PREFIX}${WAYLAND_SESSIONS_DIR}"
echo "==> Portal config dir:        ${DESTDIR_PREFIX}${PORTAL_DATA_DIR}"
echo "==> PAM service dir:          ${DESTDIR_PREFIX}${PAM_DIR}"

${SUDO} install -d "${DESTDIR_PREFIX}${BINDIR}"
for bin in "${REQUIRED_BINS[@]}"; do
    ${SUDO} install -m 0755 "${BUILD_DIR}/${bin}" "${DESTDIR_PREFIX}${BINDIR}/${bin}"
done
${SUDO} install -m 0755 "${TMPDIR}/pane-session" "${DESTDIR_PREFIX}${BINDIR}/pane-session"
${SUDO} install -Dm 0755 "${REPO_ROOT}/packaging/umbriel" "${DESTDIR_PREFIX}${BINDIR}/pane-compat/umbriel"

${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/pane-session.target" \
    "${DESTDIR_PREFIX}/usr/local/lib/systemd/user/pane-session.target"
${SUDO} install -Dm 0644 "${TMPDIR}/pane-compositor.desktop" \
    "${DESTDIR_PREFIX}${WAYLAND_SESSIONS_DIR}/pane-compositor.desktop"
${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/pane-settings.desktop" \
    "${DESTDIR_PREFIX}${APPLICATIONS_DIR}/pane-settings.desktop"
${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/applications.menu" \
    "${DESTDIR_PREFIX}${PREFIX}/share/pane/xdg/menus/applications.menu"
${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/pane-mimeapps.list" \
    "${DESTDIR_PREFIX}${APPLICATIONS_DIR}/pane-mimeapps.list"
${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/xdg-desktop-portal/pane-portals.conf" \
    "${DESTDIR_PREFIX}${PORTAL_DATA_DIR}/pane-portals.conf"
${SUDO} install -Dm 0644 "${REPO_ROOT}/packaging/xdg-desktop-portal/portals/pane.portal" \
    "${DESTDIR_PREFIX}${PORTAL_DATA_DIR}/portals/pane.portal"
${SUDO} install -Dm 0644 "${TMPDIR}/org.freedesktop.impl.portal.desktop.pane.service" \
    "${DESTDIR_PREFIX}${DBUS_SERVICES_DIR}/org.freedesktop.impl.portal.desktop.pane.service"
${SUDO} install -Dm 0644 "${REPO_ROOT}/lockscreen/pam/pane-lockscreen" \
    "${DESTDIR_PREFIX}${PAM_DIR}/pane-lockscreen"

echo ""
echo "PaneCompositor has been installed to ${DESTDIR_PREFIX}${PREFIX} and registered with SDDM."
echo "  Session file: ${DESTDIR_PREFIX}${WAYLAND_SESSIONS_DIR}/pane-compositor.desktop"
echo "  Session exec: ${BINDIR}/pane-session"
echo "  Default apps: ${DESTDIR_PREFIX}${APPLICATIONS_DIR}/pane-mimeapps.list"
echo "  Portal conf:  ${DESTDIR_PREFIX}${PORTAL_DATA_DIR}/pane-portals.conf"
echo "  Portal desc:  ${DESTDIR_PREFIX}${PORTAL_DATA_DIR}/portals/pane.portal"
echo "  PAM service:  ${DESTDIR_PREFIX}${PAM_DIR}/pane-lockscreen"

if ! command -v pipewire >/dev/null 2>&1; then
    echo ""
    echo "Note: pipewire does not appear to be installed yet."
    echo "      ScreenCast screen recording and sharing via pane-portal require pipewire and wireplumber."
fi
