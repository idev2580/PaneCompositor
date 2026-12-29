#!/bin/sh
# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
set -eu

unset DISPLAY WAYLAND_DISPLAY PANE_PORTAL_SYNC_ENV
runtime=$(mktemp -d "${TMPDIR:-/tmp}/pane-titlebar.XXXXXX")
trap 'rm -rf "$runtime"' EXIT
export XDG_RUNTIME_DIR="$runtime" WLR_BACKENDS=headless WLR_RENDERER=pixman
export WLR_HEADLESS_OUTPUTS=1 PANE_TEST_INPUT=1 PANE_NO_SETTINGS_DAEMON=1
export PANE_SHELL_EXECUTABLE=/bin/true PANE_POLKIT_AGENT_EXECUTABLE=/bin/true
export PANE_PORTAL_EXECUTABLE=/bin/true PANE_OSK_EXECUTABLE=/bin/true
dbus-run-session -- "$1"
