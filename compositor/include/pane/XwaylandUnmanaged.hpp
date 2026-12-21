// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_scene_tree;
struct wlr_surface;
struct wlr_xwayland_surface;

namespace pane {

class Server;
class XwaylandManager;
class XwaylandSceneSurface;

// An override-redirect X11 window (menu, tooltip, drop-down, drag icon).
// X11 window managers do not manage these: it is shown where X11 put it,
// above the managed windows (decision X3 in docs/design/Xwayland.md).
class XwaylandUnmanaged final {
public:
	static std::unique_ptr<XwaylandUnmanaged> create(Server& server,
		XwaylandManager& manager, wlr_xwayland_surface* surface);
	~XwaylandUnmanaged();

	XwaylandUnmanaged(const XwaylandUnmanaged&) = delete;
	XwaylandUnmanaged& operator=(const XwaylandUnmanaged&) = delete;

	[[nodiscard]] wlr_xwayland_surface* xwaylandSurface() const noexcept {
		return xsurface_;
	}
	void handleScaleChange();
	// True while this is a mapped menu-like window (not a tooltip,
	// notification or drag icon). X11 apps hold a pointer grab while a
	// menu is open and close it when the click lands outside it.
	[[nodiscard]] bool takesOutsidePress() const noexcept;
	[[nodiscard]] wlr_surface* surface() const noexcept;
	[[nodiscard]] wlr_scene_tree* tree() const noexcept { return tree_; }

private:
	XwaylandUnmanaged(Server& server, XwaylandManager& manager,
		wlr_xwayland_surface* surface) noexcept;
	bool initialize();
	void associate();
	void dissociate();
	void onMap();
	void onUnmap();
	void updatePosition();

	static void handleDestroy(wl_listener* listener, void* data);
	static void handleAssociate(wl_listener* listener, void* data);
	static void handleDissociate(wl_listener* listener, void* data);
	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleRequestConfigure(wl_listener* listener, void* data);
	static void handleSetGeometry(wl_listener* listener, void* data);
	static void handleSetOverrideRedirect(wl_listener* listener, void* data);

	Server& server_;
	XwaylandManager& manager_;
	wlr_xwayland_surface* xsurface_{};
	wlr_scene_tree* tree_{};
	std::unique_ptr<XwaylandSceneSurface> content_;
	bool mapped_{};
	SignalListener destroyListener_;
	SignalListener associateListener_;
	SignalListener dissociateListener_;
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener requestConfigureListener_;
	SignalListener setGeometryListener_;
	SignalListener setOverrideRedirectListener_;
};

} // namespace pane
