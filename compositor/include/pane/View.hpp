// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>
#include <optional>
#include "pane/SnapLayout.hpp"

extern "C" {
#include <wlr/util/box.h>
}

struct wl_signal;
struct wlr_scene_tree;
struct wlr_surface;
struct wlr_output;

namespace pane {

// A managed window. The compositor's window management (focus, pointer and
// touch move/resize, maximize, minimize, taskbar) works on this interface;
// XdgView implements it for xdg-shell toplevels and XwaylandView for X11
// windows managed through Xwayland.
//
// Coordinates are layout coordinates. sceneTree()'s position is the
// top-left corner of the visible window, and geometry() gives the visible
// window size (geometry().x/y are only meaningful to the implementation).
class Server;

class View {
public:
	virtual ~View() { unpairSnap(); }

	View(const View&) = delete;
	View& operator=(const View&) = delete;

	// The surface that receives keyboard focus and identifies the window.
	[[nodiscard]] virtual wlr_surface* surface() const noexcept = 0;
	[[nodiscard]] virtual wlr_box geometry() const noexcept = 0;
	[[nodiscard]] virtual const char* title() const noexcept = 0;
	[[nodiscard]] virtual const char* appId() const noexcept = 0;
	// Emitted when title() or appId() change (ForeignToplevel listens).
	[[nodiscard]] virtual wl_signal& titleChanged() noexcept = 0;
	[[nodiscard]] virtual wl_signal& appIdChanged() noexcept = 0;
	// The state last sent to the client (what the window is becoming).
	[[nodiscard]] virtual bool maximizeScheduled() const noexcept = 0;
	[[nodiscard]] virtual bool fullscreenScheduled() const noexcept = 0;
	// The state the window currently shows.
	[[nodiscard]] virtual bool maximizedState() const noexcept = 0;
	[[nodiscard]] virtual bool fullscreenState() const noexcept = 0;
	// Asks the window to take this visible size (interactive resize).
	virtual void requestSize(int width, int height) = 0;

	virtual void focus(wlr_surface* surface) = 0;
	virtual void close() = 0;
	virtual void setActive(bool active) = 0;
	virtual void refreshLayout() = 0;
	virtual void setPosition(int x, int y) = 0;
	virtual void maximize(wlr_output* output) = 0;
	// Applies a foreign-toplevel (un)maximize request. Fullscreen wins:
	// requests are ignored while fullscreen.
	virtual void setMaximized(bool maximized) = 0;
	// Hides (true) or re-shows (false) a mapped view without unmapping it,
	// so taskbars keep listing minimized windows.
	virtual void setMinimized(bool minimized) = 0;
	// Both window systems share pairing, preview and divider resizing.
	void snap(wlr_output* output, SnapSide side);
	[[nodiscard]] std::optional<SnapSide> snapSide() const noexcept { return configuredSnap_; }
	[[nodiscard]] wlr_box snapArea(wlr_output* output, SnapSide side) const;
	void resizeSnap(double edgeX);
	[[nodiscard]] bool restoresOnDrag() const noexcept {
		return mapped() && !fullscreenScheduled() && (maximizeScheduled() || configuredSnap_);
	}
	virtual void restoreForDrag(int x, int y) = 0;
	virtual void moveForDrag(int x, int y) = 0;
	// Moves the view to the center of its output work area, restoring it
	// first when it is maximized or minimized. Fullscreen views are only
	// focused: repositioning them is meaningless.
	virtual void centerOnOutput() = 0;
	virtual void finishRestoreAnimation() = 0;
	[[nodiscard]] virtual wlr_box normalGeometry() const = 0;
	[[nodiscard]] virtual bool restoring() const noexcept = 0;
	[[nodiscard]] virtual bool minimized() const noexcept = 0;
	[[nodiscard]] virtual bool mapped() const noexcept = 0;
	[[nodiscard]] virtual wlr_scene_tree* sceneTree() const noexcept = 0;

protected:
	View() = default;
	virtual Server& snapServer() const = 0;
	virtual wlr_output* layoutOutput() const = 0;
	virtual int minimumWidth() const noexcept = 0;
	virtual void prepareSnap() = 0;
	virtual void applySnap(bool force, wlr_output* output) = 0;
	double snapLeftFraction(SnapSide side) const noexcept;
	View* findSnapPartner(wlr_output* output, SnapSide side) const;
	void unpairSnap() noexcept;
	std::optional<SnapSide> snap_;
	std::optional<SnapSide> configuredSnap_;
	double snapFraction_{0.5};
	View* snapPartner_{};
	bool keepGrab_{};
};

} // namespace pane
