// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <list>
#include <memory>
#include <vector>

struct wl_client;
struct wl_global;
struct wlr_scene_node;
struct wlr_seat_client;
struct wlr_surface;
struct wlr_xcursor_manager;
struct wlr_xwayland;
struct wlr_xwayland_surface;

namespace pane {

class Server;
class XwaylandOutputs;
class XwaylandUnmanaged;
class XwaylandView;

// X11 application support (requirement 17, docs/design/Xwayland.md).
//
// Owns wlroots' Xwayland integration (Xwayland process started lazily when
// the first X11 client connects, xwayland_shell_v1 and the X11 window
// manager), sorts new X11 windows into managed windows (XwaylandView, kept
// in Server's view list) and override-redirect windows such as menus and
// tooltips (XwaylandUnmanaged), and keeps the X11 coordinate scale.
//
// X11 scale (decision X4): one X11 pixel is 1/scale() layout pixels.
// "Scale X11 apps" off (default): scale() is the largest output scale, so
// X11 windows are drawn one X11 pixel per physical pixel (sharp, small).
// On: scale() is 1 and the scene enlarges X11 windows by the output scale.
class XwaylandManager final {
public:
	// Returns nullptr when Xwayland cannot be used (no Xwayland binary or
	// the wlroots setup failed); the compositor then runs without X11.
	static std::unique_ptr<XwaylandManager> create(Server& server,
		bool scaleApps);
	~XwaylandManager();

	XwaylandManager(const XwaylandManager&) = delete;
	XwaylandManager& operator=(const XwaylandManager&) = delete;

	[[nodiscard]] wlr_xwayland* handle() const noexcept { return xwayland_; }
	// The value for DISPLAY (e.g. ":1").
	[[nodiscard]] const char* displayName() const noexcept;
	[[nodiscard]] double scale() const noexcept { return scale_; }
	// The largest scale of the enabled outputs: title bars are drawn at it.
	[[nodiscard]] double outputScale() const noexcept;
	[[nodiscard]] bool scaleApps() const noexcept { return scaleApps_; }
	void setScaleApps(bool scaleApps);
	// Outputs, their scale or the work area changed.
	void refresh();

	[[nodiscard]] int toX(double layout) const noexcept;
	[[nodiscard]] double toLayout(int x) const noexcept;
	// Pixels of `surface` per layout pixel: scale() for Xwayland surfaces,
	// 1 for every other surface.
	[[nodiscard]] double inputScale(wlr_surface* surface) const noexcept;
	// An X11 size in layout pixels, the same way XwaylandSceneSurface sizes
	// the window on screen.
	[[nodiscard]] int toLayoutSize(int x) const noexcept;
	// The open X11 menu that a press at (lx, ly) outside every X11 window
	// goes to, with (sx, sy) set to the press in that menu's X11 pixels
	// (outside its bounds). X11 has no way to see a click on a Wayland
	// window or the desktop, so without this an open X11 menu would never
	// close on an outside click. nullptr when no menu is open.
	[[nodiscard]] wlr_surface* outsidePressTarget(double lx, double ly,
		double& sx, double& sy) const;
	[[nodiscard]] static bool isXwaylandSurface(wlr_surface* surface) noexcept;
	// False for override-redirect windows that should not get keyboard
	// focus (wlr_xwayland_surface_override_redirect_wants_focus).
	[[nodiscard]] bool acceptsFocus(wlr_surface* surface) const noexcept;
	[[nodiscard]] wlr_seat_client* seatClient() const noexcept;
	// The managed X11 window whose title bar is `node`, or nullptr.
	[[nodiscard]] XwaylandView* titleBarOwner(
		const wlr_scene_node* node) const noexcept;

	// Global filter predicate used by Server::filterGlobal.
	[[nodiscard]] bool allowsGlobal(
		const wl_client* client, const wl_global* global) const noexcept;

	// Called by the window objects.
	void addView(XwaylandView& view);
	void forgetView(XwaylandView& view);
	void removeUnmanaged(XwaylandUnmanaged& surface);
	// The override-redirect flag of `surface` changed: rebuild its object.
	void reclassify(wlr_xwayland_surface* surface);

private:
	XwaylandManager(Server& server, bool scaleApps) noexcept;
	bool initialize();
	void manage(wlr_xwayland_surface* surface);
	void applyScale();
	void updateCursor();
	void updateWorkarea();
	void updateXftDpi();
	[[nodiscard]] double wantedScale() const noexcept;

	static bool filterGlobal(const wl_client* client, const wl_global* global,
		void* data);
	static void handleNewSurface(wl_listener* listener, void* data);
	static void handleReady(wl_listener* listener, void* data);

	Server& server_;
	wlr_xwayland* xwayland_{};
	std::unique_ptr<XwaylandOutputs> outputs_;
	// Kept apart from outputs_: the global filter still has to recognise the
	// global while ~XwaylandOutputs destroys it (outputs_ is null by then).
	const wl_global* outputsGlobal_{};
	wlr_xcursor_manager* xcursorManager_{};
	std::vector<XwaylandView*> views_;
	std::list<std::unique_ptr<XwaylandUnmanaged>> unmanaged_;
	bool scaleApps_{};
	double scale_{1.0};
	SignalListener newSurfaceListener_;
	SignalListener readyListener_;
};

} // namespace pane
