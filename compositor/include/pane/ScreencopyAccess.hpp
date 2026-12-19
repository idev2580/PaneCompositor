#pragma once

#include <wayland-server-core.h>

struct wlr_screencopy_manager_v1;

namespace pane {

// Limits wlr-screencopy-unstable-v1 (reading the screen) to the clients
// the compositor connects itself, i.e. the grim run of a screenshot.
// Other Wayland clients never see the screencopy global: a
// wl_display_set_global_filter filter hides it from them. The filter is
// installed before any client connects and answers the same way for a
// client all its life, as the libwayland documentation requires.
class ScreencopyAccess final {
public:
	ScreencopyAccess(wl_display* display, wlr_screencopy_manager_v1* manager);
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
	static bool filterGlobal(const wl_client* client, const wl_global* global,
		void* data);
	static void handleClientDestroy(wl_listener* listener, void* data);

	wl_display* display_{};
	const wl_global* screencopyGlobal_{};
	wl_client* trustedClient_{};
	wl_listener clientDestroy_{};
};

} // namespace pane
