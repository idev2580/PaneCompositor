// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wl_listener;
struct wlr_scene_buffer;
struct wlr_scene_node;
struct wlr_scene_surface;
struct wlr_scene_tree;
struct wlr_surface;

namespace pane {

// Shows one Xwayland wl_surface in the scene, shrunk by the X11 scale factor.
//
// Xwayland draws X11 windows at X11 pixel size. When X11 coordinates are
// `scale` times layout coordinates (see XwaylandOutputs), a window `w` X11
// pixels wide covers `w / scale` layout pixels: the scene buffer's
// destination size is set to that after every commit, and pointer/touch
// coordinates found by wlr_scene_node_at() are converted back to X11
// pixels through the buffer's point_accepts_input hook.
class XwaylandSceneSurface final {
public:
	static std::unique_ptr<XwaylandSceneSurface> create(
		wlr_scene_tree* parent, wlr_surface* surface, double scale);
	~XwaylandSceneSurface();

	XwaylandSceneSurface(const XwaylandSceneSurface&) = delete;
	XwaylandSceneSurface& operator=(const XwaylandSceneSurface&) = delete;

	// An X11 size in layout pixels at `scale`.
	[[nodiscard]] static int toLayout(int pixels, double scale) noexcept;

	void setScale(double scale);
	[[nodiscard]] double scale() const noexcept { return scale_; }
	// Surface size in layout pixels (0 before the first buffer).
	[[nodiscard]] int width() const noexcept;
	[[nodiscard]] int height() const noexcept;
	[[nodiscard]] wlr_scene_node* node() const noexcept;

private:
	XwaylandSceneSurface(wlr_surface* surface, double scale) noexcept;
	void reconfigure(void* data);
	static bool acceptsInput(wlr_scene_buffer* buffer, double* sx, double* sy);
	static void handleCommit(wl_listener* listener, void* data);
	static void handleSurfaceDestroy(wl_listener* listener, void* data);

	wlr_surface* surface_{};
	wlr_scene_surface* sceneSurface_{};
	wlr_scene_buffer* buffer_{};
	// wlr_scene_surface's own commit handler, called from reconfigure().
	void (*sceneCommit_)(wl_listener*, void*){};
	double scale_{1.0};
	SignalListener commitListener_;
	SignalListener surfaceDestroyListener_;
};

} // namespace pane
