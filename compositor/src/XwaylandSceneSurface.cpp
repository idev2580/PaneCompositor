#include "pane/XwaylandSceneSurface.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>
#include <cmath>

namespace pane {
namespace {

int toLayout(int pixels, double scale) {
	if (pixels <= 0) return 0;
	return std::max(1, static_cast<int>(std::lround(pixels / scale)));
}

} // namespace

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
	self->buffer_ = sceneSurface->buffer;
	self->buffer_->node.data = self.get();
	self->buffer_->point_accepts_input = &XwaylandSceneSurface::acceptsInput;
	// wl_signal_emit calls listeners in the order they were added, so this
	// runs after wlr_scene_surface's own commit handler has set the
	// destination size it is about to replace.
	self->commitListener_.connect(surface->events.commit);
	self->surfaceDestroyListener_.connect(surface->events.destroy);
	self->apply();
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
	apply();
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

void XwaylandSceneSurface::apply() {
	if (!buffer_ || !surface_) return;
	const int width = this->width();
	const int height = this->height();
	if (width <= 0 || height <= 0) return;
	wlr_scene_buffer_set_dest_size(buffer_, width, height);
	if (scale_ == 1.0) {
		wlr_scene_buffer_set_opaque_region(buffer_, &surface_->opaque_region);
		return;
	}
	// The scene clips the opaque region to the destination size, so it must
	// be given in the same (layout) units. Shrink each opaque rectangle
	// inwards: rounding outwards could hide what is behind the window.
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
	wlr_scene_buffer_set_opaque_region(buffer_, &opaque);
	pixman_region32_fini(&opaque);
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
	static_cast<void>(data);
	SignalListener::owner<XwaylandSceneSurface>(listener).apply();
}

void XwaylandSceneSurface::handleSurfaceDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<XwaylandSceneSurface>(listener);
	// wlr_scene_surface destroys its buffer node with the surface.
	self.commitListener_.disconnect();
	self.surfaceDestroyListener_.disconnect();
	self.buffer_ = nullptr;
	self.surface_ = nullptr;
}

} // namespace pane
