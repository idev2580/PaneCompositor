// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <wayland-server-core.h>

struct wlr_screencopy_manager_v1;

namespace pane {

// Limits wlr-screencopy-unstable-v1 (reading the screen) to the clients
// the compositor connects itself, i.e. the grim run of a screenshot.
// Other Wayland clients never see the screencopy global: the Server's
// wl_display_set_global_filter filter asks allowsGlobal(). The answer is
// the same for a client all its life, as the libwayland documentation
// requires.
class ScreencopyAccess final {
public:
	ScreencopyAccess(wl_display* display, wlr_screencopy_manager_v1* manager);
	// False only for the screencopy global and a client not admitted.
	[[nodiscard]] bool allowsGlobal(
		const wl_client* client, const wl_global* global) const noexcept;
	~ScreencopyAccess();

	ScreencopyAccess(const ScreencopyAccess&) = delete;
	ScreencopyAccess& operator=(const ScreencopyAccess&) = delete;

	// Creates a Wayland client on `serverFd`, one end of a socketpair, and
	// allows it screencopy. Takes ownership of `serverFd` (closed on
	// failure too). Returns nullptr on failure. One client at a time: a
	// call while an earlier client is alive fails.
	wl_client* admit(int serverFd);
	// Disconnects the admitted client, if it is still connected, so the
	// next admit() does not wait for libwayland to notice it hung up.
	void revoke();

private:
	static void handleClientDestroy(wl_listener* listener, void* data);

	wl_display* display_{};
	const wl_global* screencopyGlobal_{};
	wl_client* trustedClient_{};
	wl_listener clientDestroy_{};
};

} // namespace pane
