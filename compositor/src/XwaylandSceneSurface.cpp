// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandSceneSurface.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pane {

int XwaylandSceneSurface::toLayout(int pixels, double scale) noexcept {
	if (pixels <= 0) return 0;
	// Rounds half down. At an integer scale (the usual case) an odd X11
	// size then loses its last column or row, which is cropped (see
	// reconfigure()) instead of resampling the whole window, which would
	// blur it. Sizes the compositor configures are exact multiples there.
	return std::max(1,
		static_cast<int>(std::ceil(pixels / scale - 0.5 - 1e-9)));
}

XwaylandSceneSurface::XwaylandSceneSurface(wlr_surface* surface,
		double scale) noexcept
	: surface_{surface}, scale_{scale},
	  commitListener_{this, &XwaylandSceneSurface::handleCommit},
	  surfaceDestroyListener_{this,
		  &XwaylandSceneSurface::handleSurfaceDestroy} {}

std::unique_ptr<XwaylandSceneSurface> XwaylandSceneSurface::create(
		wlr_scene_tree* parent, wlr_surface* surface, double scale) {
	auto self = std::unique_ptr<XwaylandSceneSurface>{
		new XwaylandSceneSurface{surface, scale}};
	wlr_scene_surface* sceneSurface = wlr_scene_surface_create(parent, surface);
	if (!sceneSurface) {
		return nullptr;
	}
	self->sceneSurface_ = sceneSurface;
	self->buffer_ = sceneSurface->buffer;
	self->buffer_->node.data = self.get();
	self->buffer_->point_accepts_input = &XwaylandSceneSurface::acceptsInput;
	// Take over wlr_scene_surface's commit handler and call it from ours
	// with the surface state in layout units (reconfigure()). Letting it run
	// on its own would set the X11 pixel size first and the layout size
	// right after, on every commit: two scene updates, one of them with a
	// box `scale` times too large (extra damage, output enter/leave flicker,
	// needless X11 restacking).
	wl_listener& sceneCommit = sceneSurface->WLR_PRIVATE.surface_commit;
	self->sceneCommit_ = sceneCommit.notify;
	wl_list_remove(&sceneCommit.link);
	// wlr_scene_surface removes the listener again when it is destroyed.
	wl_list_init(&sceneCommit.link);
	self->commitListener_.connect(surface->events.commit);
	self->surfaceDestroyListener_.connect(surface->events.destroy);
	self->reconfigure(nullptr);
	return self;
}

XwaylandSceneSurface::~XwaylandSceneSurface() {
	commitListener_.disconnect();
	surfaceDestroyListener_.disconnect();
	if (buffer_) {
		wlr_scene_node_destroy(&buffer_->node);
		buffer_ = nullptr;
	}
}

void XwaylandSceneSurface::setScale(double scale) {
	if (scale <= 0.0 || scale == scale_) return;
	scale_ = scale;
	reconfigure(nullptr);
}

int XwaylandSceneSurface::width() const noexcept {
	return surface_ ? toLayout(surface_->current.width, scale_) : 0;
}

int XwaylandSceneSurface::height() const noexcept {
	return surface_ ? toLayout(surface_->current.height, scale_) : 0;
}

wlr_scene_node* XwaylandSceneSurface::node() const noexcept {
	return buffer_ ? &buffer_->node : nullptr;
}

void XwaylandSceneSurface::reconfigure(void* data) {
	if (!sceneSurface_ || !surface_ || !sceneCommit_) return;
	wl_listener* listener = &sceneSurface_->WLR_PRIVATE.surface_commit;
	wlr_surface_state& state = surface_->current;
	if (scale_ == 1.0 || state.width <= 0 || state.height <= 0) {
		sceneCommit_(listener, data);
		return;
	}
	// wlroots' handler sizes the scene buffer from current.width/height,
	// crops it to current.buffer_width/height (no viewport on Xwayland
	// surfaces, buffer scale 1) and copies the opaque region. Hand it the
	// layout-unit values for the duration of the call, then put the
	// surface's own state back; nothing else runs in between.
	const int width = state.width;
	const int height = state.height;
	const int bufferWidth = state.buffer_width;
	const int bufferHeight = state.buffer_height;
	const int layoutWidth = toLayout(width, scale_);
	const int layoutHeight = toLayout(height, scale_);
	state.width = layoutWidth;
	state.height = layoutHeight;
	state.buffer_width = std::min(bufferWidth,
		static_cast<int>(std::lround(layoutWidth * scale_)));
	state.buffer_height = std::min(bufferHeight,
		static_cast<int>(std::lround(layoutHeight * scale_)));
	// The scene clips the opaque region to the destination size, so it must
	// be in layout units too. Shrink each opaque rectangle inwards: rounding
	// outwards could hide what is behind the window.
	pixman_region32_t opaque;
	pixman_region32_init(&opaque);
	int count = 0;
	const pixman_box32_t* boxes =
		pixman_region32_rectangles(&surface_->opaque_region, &count);
	for (int i = 0; i < count; ++i) {
		const int x1 = static_cast<int>(std::ceil(boxes[i].x1 / scale_));
		const int y1 = static_cast<int>(std::ceil(boxes[i].y1 / scale_));
		const int x2 = static_cast<int>(std::floor(boxes[i].x2 / scale_));
		const int y2 = static_cast<int>(std::floor(boxes[i].y2 / scale_));
		if (x2 > x1 && y2 > y1) {
			pixman_region32_union_rect(&opaque, &opaque, x1, y1,
				static_cast<unsigned>(x2 - x1), static_cast<unsigned>(y2 - y1));
		}
	}
	std::swap(surface_->opaque_region, opaque);
	sceneCommit_(listener, data);
	std::swap(surface_->opaque_region, opaque);
	pixman_region32_fini(&opaque);
	state.width = width;
	state.height = height;
	state.buffer_width = bufferWidth;
	state.buffer_height = bufferHeight;
}

bool XwaylandSceneSurface::acceptsInput(wlr_scene_buffer* buffer,
		double* sx, double* sy) {
	auto* self = static_cast<XwaylandSceneSurface*>(buffer->node.data);
	if (!self || !self->surface_) return false;
	// wlr_scene_node_at() hands the converted coordinates back to its
	// caller, so seat events get X11 pixels.
	*sx *= self->scale_;
	*sy *= self->scale_;
	return wlr_surface_point_accepts_input(self->surface_, *sx, *sy);
}

void XwaylandSceneSurface::handleCommit(wl_listener* listener, void* data) {
	SignalListener::owner<XwaylandSceneSurface>(listener).reconfigure(data);
}

void XwaylandSceneSurface::handleSurfaceDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<XwaylandSceneSurface>(listener);
	// wlr_scene_surface destroys its buffer node with the surface.
	self.commitListener_.disconnect();
	self.surfaceDestroyListener_.disconnect();
	self.buffer_ = nullptr;
	self.sceneSurface_ = nullptr;
	self.surface_ = nullptr;
}

} // namespace pane
