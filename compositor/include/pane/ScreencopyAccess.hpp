// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <wayland-server-core.h>

#include <vector>

struct wlr_ext_image_copy_capture_manager_v1;
struct wlr_ext_output_image_capture_source_manager_v1;
struct wlr_screencopy_manager_v1;

namespace pane {

// Limits screen-capture globals (wlr-screencopy-unstable-v1 and
// ext-image-copy-capture-v1 / ext-image-capture-source-v1) to trusted
// clients: the grim process connected by the compositor itself, and
// xdg-desktop-portal-wlr running under the same user UID.
// Other Wayland clients never see these globals: the Server's
// wl_display_set_global_filter asks allowsGlobal(). The answer is the
// same for a client all its life, as libwayland requires.
class ScreencopyAccess final {
public:
	ScreencopyAccess(wl_display* display, wlr_screencopy_manager_v1* manager,
		wlr_ext_image_copy_capture_manager_v1* copyCaptureManager = nullptr,
		wlr_ext_output_image_capture_source_manager_v1* outputSourceManager =
			nullptr);
	// False only for a guarded capture global and an untrusted client.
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
	[[nodiscard]] static bool isTrustedPortalClient(
		const wl_client* client) noexcept;
	static void handleClientDestroy(wl_listener* listener, void* data);

	wl_display* display_{};
	std::vector<const wl_global*> captureGlobals_;
	wl_client* trustedClient_{};
	wl_listener clientDestroy_{};
};

} // namespace pane
