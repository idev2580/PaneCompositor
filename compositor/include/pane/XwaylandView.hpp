// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"
#include "pane/View.hpp"
#include "pane/XwaylandTitleBar.hpp"

#include <memory>
#include <optional>

extern "C" {
#include <wlr/util/box.h>
}

struct wlr_scene_node;
struct wlr_scene_tree;
struct wlr_surface;
struct wlr_output;
struct wlr_xwayland_surface;

namespace pane {

class Server;
class ExtForeignToplevel;
class ForeignToplevel;
class WindowRestoreAnimation;
class XwaylandManager;
class XwaylandSceneSurface;

// A managed X11 window (not override-redirect).
//
// The window frame is the optional compositor title bar plus the X11
// window below it. sceneTree() sits at the frame's top-left corner in
// layout coordinates; the X11 window's own position is kept equal to the
// content's layout position converted to X11 pixels, so X11 clients place
// their menus correctly.
class XwaylandView final : public View {
public:
	static std::unique_ptr<XwaylandView> create(Server& server,
		XwaylandManager& manager, wlr_xwayland_surface* surface);
	~XwaylandView() override;

	XwaylandView(const XwaylandView&) = delete;
	XwaylandView& operator=(const XwaylandView&) = delete;

	[[nodiscard]] pid_t clientPid() const noexcept override;
	[[nodiscard]] bool active() const noexcept override { return active_; }
	[[nodiscard]] std::string toplevelIdentifier() const override;
	[[nodiscard]] wlr_surface* surface() const noexcept override;
	[[nodiscard]] wlr_box geometry() const noexcept override;
	[[nodiscard]] const char* title() const noexcept override;
	[[nodiscard]] const char* appId() const noexcept override;
	[[nodiscard]] wl_signal& titleChanged() noexcept override;
	[[nodiscard]] wl_signal& appIdChanged() noexcept override;
	[[nodiscard]] bool maximizeScheduled() const noexcept override {
		return maximized_;
	}
	[[nodiscard]] bool fullscreenScheduled() const noexcept override {
		return fullscreen_;
	}
	[[nodiscard]] bool maximizedState() const noexcept override {
		return maximized_;
	}
	[[nodiscard]] bool fullscreenState() const noexcept override {
		return fullscreen_;
	}
	void requestSize(int width, int height) override;

	void focus(wlr_surface* surface) override;
	void close() override;
	void setActive(bool active) override;
	void refreshLayout() override;
	void refreshColors() override;
	void setPosition(int x, int y) override;
	void maximize(wlr_output* output) override;
	void setMaximized(bool maximized) override;
	void setMinimized(bool minimized) override;
	void restoreForDrag(int x, int y) override;
	void moveForDrag(int x, int y) override;
	void centerOnOutput() override;
	void finishRestoreAnimation() override;
	[[nodiscard]] wlr_box normalGeometry() const override;
	[[nodiscard]] bool restoring() const noexcept override;
	[[nodiscard]] bool minimized() const noexcept override { return minimized_; }
	[[nodiscard]] bool mapped() const noexcept override { return mapped_; }
	[[nodiscard]] wlr_scene_tree* sceneTree() const noexcept override {
		return sceneTree_;
	}

	[[nodiscard]] wlr_xwayland_surface* xwaylandSurface() const noexcept {
		return xsurface_;
	}
	// The X11 scale or the output scale changed.
	void handleScaleChange();
	// Title bar support for pointer and touch (Cursor, Touch).
	[[nodiscard]] bool ownsTitleBar(const wlr_scene_node* node) const noexcept;
	[[nodiscard]] XwaylandTitleBar::Part titleBarPartAt(double lx,
		double ly) const noexcept;
	// Runs a title bar button (Minimize, Maximize, Close).
	void pressTitleBarButton(XwaylandTitleBar::Part part);

private:
	XwaylandView(Server& server, XwaylandManager& manager,
		wlr_xwayland_surface* surface) noexcept;
	bool initialize();
	void associate();
	void dissociate();
	void onMap();
	void onUnmap();
	[[nodiscard]] bool decorated() const noexcept;
	[[nodiscard]] int titleHeight() const noexcept;
	[[nodiscard]] int contentWidth() const noexcept;
	[[nodiscard]] int contentHeight() const noexcept;
	// Frame (title bar + window) placement in layout coordinates.
	Server& snapServer() const override { return server_; }
	wlr_output* layoutOutput() const override { return currentOutput(); }
	int minimumWidth() const noexcept override { return 120; }
	void prepareSnap() override;
	void applySnap(bool force, wlr_output* output) override;
	void clearSnap();
	void placeFrame(const wlr_box& frame);
	// Sends the current position and the given content size to X11.
	void configureContent(int width, int height);
	// Configures the X11 window at its scene position with a size in X11
	// pixels.
	void configureX(int width, int height);
	[[nodiscard]] int xSpan(int start, int length) const noexcept;
	// Width of the window with its title bar, which can be wider than the
	// X11 window (XwaylandTitleBar::minimumWidth).
	[[nodiscard]] int frameWidth() const noexcept;
	void updateDecoration();
	void updateTitleBar();
	void setFullscreen(bool fullscreen);
	void unmaximize();
	void placeInitially();
	[[nodiscard]] wlr_output* currentOutput() const noexcept;

	static void handleDestroy(wl_listener* listener, void* data);
	static void handleAssociate(wl_listener* listener, void* data);
	static void handleDissociate(wl_listener* listener, void* data);
	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleCommit(wl_listener* listener, void* data);
	static void handleMapRequest(wl_listener* listener, void* data);
	static void handleRequestConfigure(wl_listener* listener, void* data);
	static void handleRequestMove(wl_listener* listener, void* data);
	static void handleRequestResize(wl_listener* listener, void* data);
	static void handleRequestMaximize(wl_listener* listener, void* data);
	static void handleRequestFullscreen(wl_listener* listener, void* data);
	static void handleRequestMinimize(wl_listener* listener, void* data);
	static void handleRequestActivate(wl_listener* listener, void* data);
	static void handleSetTitle(wl_listener* listener, void* data);
	static void handleSetDecorations(wl_listener* listener, void* data);
	static void handleSetOverrideRedirect(wl_listener* listener, void* data);

	Server& server_;
	XwaylandManager& manager_;
	wlr_xwayland_surface* xsurface_{};
	wlr_scene_tree* sceneTree_{};
	wlr_scene_tree* contentTree_{};
	std::unique_ptr<XwaylandSceneSurface> content_;
	std::unique_ptr<XwaylandTitleBar> titleBar_;
	std::unique_ptr<ForeignToplevel> foreign_;
	std::unique_ptr<ExtForeignToplevel> extForeign_;
	std::unique_ptr<WindowRestoreAnimation> restoreAnimation_;
	bool mapped_{};
	bool placed_{};
	bool active_{};
	bool maximized_{};
	bool fullscreen_{};
	bool minimized_{};
	// Frame geometry to go back to after maximize, and after fullscreen.
	std::optional<wlr_box> restoreGeometry_;
	std::optional<wlr_box> fullscreenRestore_;
	bool maximizedBeforeFullscreen_{};
	SignalListener destroyListener_;
	SignalListener associateListener_;
	SignalListener dissociateListener_;
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener commitListener_;
	SignalListener mapRequestListener_;
	SignalListener requestConfigureListener_;
	SignalListener requestMoveListener_;
	SignalListener requestResizeListener_;
	SignalListener requestMaximizeListener_;
	SignalListener requestFullscreenListener_;
	SignalListener requestMinimizeListener_;
	SignalListener requestActivateListener_;
	SignalListener setTitleListener_;
	SignalListener setDecorationsListener_;
	SignalListener setOverrideRedirectListener_;
};

} // namespace pane
