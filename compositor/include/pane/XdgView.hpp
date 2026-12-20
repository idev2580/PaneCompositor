#pragma once

#include "pane/SignalListener.hpp"
#include "pane/View.hpp"

#include <memory>
#include <cstdint>
#include <optional>

extern "C" {
#include <wlr/util/box.h>
}

struct wlr_scene_tree;
struct wlr_surface;
struct wlr_output;
struct wlr_xdg_toplevel;

namespace pane {

class Server;
class ForeignToplevel;
class WindowRestoreAnimation;

// A managed xdg-shell toplevel.
class XdgView final : public View {
public:
	static std::unique_ptr<XdgView> create(Server& server,
		wlr_xdg_toplevel* toplevel);
	~XdgView() override;

	XdgView(const XdgView&) = delete;
	XdgView& operator=(const XdgView&) = delete;

	[[nodiscard]] wlr_surface* surface() const noexcept override;
	[[nodiscard]] wlr_box geometry() const noexcept override;
	[[nodiscard]] const char* title() const noexcept override;
	[[nodiscard]] const char* appId() const noexcept override;
	[[nodiscard]] wl_signal& titleChanged() noexcept override;
	[[nodiscard]] wl_signal& appIdChanged() noexcept override;
	[[nodiscard]] bool maximizeScheduled() const noexcept override;
	[[nodiscard]] bool fullscreenScheduled() const noexcept override;
	[[nodiscard]] bool maximizedState() const noexcept override;
	[[nodiscard]] bool fullscreenState() const noexcept override;
	void requestSize(int width, int height) override;

	void focus(wlr_surface* surface) override;
	void close() override;
	void setActive(bool active) override;
	void refreshLayout() override;
	void setPosition(int x, int y) override;
	void maximize(wlr_output* output) override;
	void setMaximized(bool maximized) override;
	void setMinimized(bool minimized) override;
	void snap(wlr_output* output, SnapSide side);
	// The side the view is configured on, or none.
	[[nodiscard]] std::optional<SnapSide> snapSide() const noexcept {
		return configuredSnap_;
	}
	// The box snap(output, side) would give the view now.
	[[nodiscard]] wlr_box snapArea(wlr_output* output, SnapSide side) const;
	// Moves the inner edge of a snapped view, and its partner's, to layout
	// x `edgeX`, keeping each window at least its minimum width.
	void resizeSnap(double edgeX);
	// True while a drag must first restore the view's normal size.
	[[nodiscard]] bool restoresOnDrag() const noexcept {
		return mapped_ && !fullscreen_ && (maximized_ || configuredSnap_);
	}
	void restoreForDrag(int x, int y) override;
	void moveForDrag(int x, int y) override;
	void centerOnOutput() override;
	void finishRestoreAnimation() override;
	[[nodiscard]] wlr_box normalGeometry() const override;
	[[nodiscard]] bool restoring() const noexcept override;
	[[nodiscard]] bool minimized() const noexcept override { return minimized_; }

	[[nodiscard]] bool mapped() const noexcept override { return mapped_; }
	[[nodiscard]] wlr_xdg_toplevel* toplevel() const noexcept {
		return toplevel_;
	}
	[[nodiscard]] wlr_scene_tree* sceneTree() const noexcept override {
		return sceneTree_;
	}

private:
	XdgView(Server& server, wlr_xdg_toplevel* toplevel) noexcept;
	bool initialize();
	void configureLayout(bool force = true, wlr_output* preferredOutput = nullptr);
	void applyPosition();

	[[nodiscard]] bool managedLayout() const noexcept {
		return maximized_ || fullscreen_ || configuredSnap_;
	}
	[[nodiscard]] wlr_output* layoutOutput() const;
	// The left part's share of the width for this view on `side`: the
	// partner's own share when it holds the left part.
	[[nodiscard]] double snapLeftFraction(SnapSide side) const noexcept;
	[[nodiscard]] XdgView* findSnapPartner(wlr_output* output, SnapSide side) const;
	[[nodiscard]] int minimumWidth() const noexcept;
	void setTiledEdges(std::optional<SnapSide> side);
	void anchorSnapped();
	void unpairSnap() noexcept;

	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleCommit(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);
	static void handleRequestMove(wl_listener* listener, void* data);
	static void handleRequestResize(wl_listener* listener, void* data);
	static void handleRequestMaximize(wl_listener* listener, void* data);
	static void handleRequestFullscreen(wl_listener* listener, void* data);
	static void handleRequestMinimize(wl_listener* listener, void* data);

	Server& server_;
	wlr_xdg_toplevel* toplevel_{};
	wlr_scene_tree* sceneTree_{};
	bool mapped_{};
	bool maximized_{};
	bool fullscreen_{};
	bool minimized_{};
	// Snap side asked for; maximize and fullscreen take precedence.
	std::optional<SnapSide> snap_;
	// Snap side last sent to the client.
	std::optional<SnapSide> configuredSnap_;
	// This view's share of the work-area width while snapped.
	double snapFraction_{0.5};
	XdgView* snapPartner_{};
	// Set while resizeSnap reconfigures the view that is being resized, so
	// the configure does not end that resize grab.
	bool keepGrab_{};
	std::optional<wlr_box> restoreGeometry_;
	std::optional<wlr_box> configuredArea_;
	std::optional<wlr_box> pendingGeometry_;
	std::uint32_t layoutSerial_{};
	std::unique_ptr<ForeignToplevel> foreign_;
	std::unique_ptr<WindowRestoreAnimation> restoreAnimation_;
	bool restoreFromDrag_{};
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener commitListener_;
	SignalListener destroyListener_;
	SignalListener requestMoveListener_;
	SignalListener requestResizeListener_;
	SignalListener requestMaximizeListener_;
	SignalListener requestFullscreenListener_;
	SignalListener requestMinimizeListener_;
};

} // namespace pane
