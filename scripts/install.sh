#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Builds and installs PaneCompositor and registers it as an SDDM Wayland session
# together with xdg-desktop-portal and PAM configuration.
#
# Default prefix: /opt/pane-compositor (falls back to /usr/local if /opt cannot
# be used, or when --usr-local / --prefix /usr/local is given).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

PREFIX="/opt/pane-compositor"
EXPLICIT_PREFIX=0
BUILD_DIR="${REPO_ROOT}/build-install"
BUILD_TYPE="Release"
SKIP_BUILD=0
PAM_DIR="/etc/pam.d"
WAYLAND_SESSIONS_DIR="/usr/local/share/wayland-sessions"
PORTAL_DATA_DIR="/usr/local/share/xdg-desktop-portal"
DBUS_SERVICES_DIR="/usr/local/share/dbus-1/services"

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Options:
  --prefix <dir>       Install prefix (default: /opt/pane-compositor)
  --usr-local          Install into /usr/local instead of /opt/pane-compositor
  --build-dir <dir>    CMake build directory (default: <repo>/build-install)
  --build-type <type>  CMake build type (default: Release)
  --skip-build         Skip cmake configure/build and install from --build-dir
  --pam-dir <dir>      PAM service directory (default: /etc/pam.d)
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
        --build-type)
            BUILD_TYPE="$2"
            shift 2
            ;;
        --skip-build)
            SKIP_BUILD=1
            shift
            ;;
        --pam-dir)
            PAM_DIR="$2"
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

SUDO=""
if [ "$(id -u)" -ne 0 ]; then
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
    if ! ${SUDO} mkdir -p "${PREFIX}" 2>/dev/null; then
        echo "Warning: could not prepare /opt/pane-compositor; falling back to /usr/local" >&2
        PREFIX="/usr/local"
    fi
fi

echo "==> Target prefix: ${PREFIX}"
echo "==> SDDM Wayland session dir: ${WAYLAND_SESSIONS_DIR}"
echo "==> Portal config dir: ${PORTAL_DATA_DIR}"
echo "==> PAM service dir: ${PAM_DIR}"

if [ "${SKIP_BUILD}" -eq 0 ]; then
    echo "==> Configuring CMake (${BUILD_TYPE}) in ${BUILD_DIR}"
    cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" \
        -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
        -DCMAKE_INSTALL_PREFIX="${PREFIX}" \
        -DPANE_PAM_DIR="${PAM_DIR}" \
        -DPANE_WAYLAND_SESSIONS_DIR="${WAYLAND_SESSIONS_DIR}" \
        -DPANE_PORTAL_DATA_DIR="${PORTAL_DATA_DIR}" \
        -DPANE_DBUS_SERVICES_DIR="${DBUS_SERVICES_DIR}" \
        -DBUILD_TESTING=OFF

    echo "==> Building PaneCompositor"
    JOBS="$(command -v nproc >/dev/null 2>&1 && nproc || echo 4)"
    if [ "${JOBS}" -gt 8 ]; then
        JOBS=8
    fi
    cmake --build "${BUILD_DIR}" --parallel "${JOBS}"
fi

echo "==> Installing files"
${SUDO} cmake --install "${BUILD_DIR}"

echo ""
echo "PaneCompositor has been installed to ${PREFIX} and registered with SDDM."
echo "  Session file: ${WAYLAND_SESSIONS_DIR}/pane-compositor.desktop"
echo "  Session exec: ${PREFIX}/bin/pane-session"
echo "  Portal conf:  ${PORTAL_DATA_DIR}/pane-portals.conf"
echo "  Portal desc:  ${PORTAL_DATA_DIR}/portals/pane.portal"
echo "  PAM service:  ${PAM_DIR}/pane-lockscreen"

if [ ! -e /usr/share/xdg-desktop-portal/portals/wlr.portal ] && \
   [ ! -e /usr/local/share/xdg-desktop-portal/portals/wlr.portal ]; then
    echo ""
    echo "Note: xdg-desktop-portal-wlr does not appear to be installed yet."
    echo "      ScreenCast and Screenshot portals use xdg-desktop-portal-wlr."
    echo "      Install it with your package manager (e.g. 'sudo zypper install xdg-desktop-portal-wlr')."
fi
