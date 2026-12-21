// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane {

// Exports Wayland desktop identity variables (XDG_SESSION_TYPE,
// XDG_CURRENT_DESKTOP) and propagates them with WAYLAND_DISPLAY / DISPLAY to
// D-Bus and systemd user activation environments so xdg-desktop-portal and its
// backends (xdg-desktop-portal-wlr, xdg-desktop-portal-kde, pane.portal)
// connect to this compositor session.
class PortalEnvironment final {
public:
	// Sets XDG_SESSION_TYPE=wayland and XDG_CURRENT_DESKTOP=Pane in the
	// compositor environment. When `hasSession` is true (a real seat session
	// such as SDDM or TTY), also syncs the D-Bus/systemd activation
	// environment so user-bus portals pick up the session. Nested/headless
	// runs skip updating the shared host activation environment unless
	// PANE_PORTAL_SYNC_ENV=1 is set.
	static void configure(bool hasSession);
};

} // namespace pane
