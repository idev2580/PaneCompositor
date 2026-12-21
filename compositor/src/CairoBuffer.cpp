// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/CairoBuffer.hpp"

#include "pane/Wlroots.hpp"

extern "C" {
#include <cairo.h>
#include <wlr/interfaces/wlr_buffer.h>
}

#include <cstddef>
#include <cstdint>
#include <new>

namespace pane {
namespace {

// DRM_FORMAT_ARGB8888 (drm_fourcc.h: fourcc_code('A', 'R', '2', '4')).
// Cairo's CAIRO_FORMAT_ARGB32 is premultiplied 32-bit ARGB in native byte
// order, which is this format on little-endian machines.
constexpr std::uint32_t drmFormatArgb8888 = 0x34325241U;

struct CairoBuffer {
	wlr_buffer base{};
	cairo_surface_t* surface{};
};

CairoBuffer* fromBuffer(wlr_buffer* buffer) {
	return reinterpret_cast<CairoBuffer*>(
		reinterpret_cast<char*>(buffer) - offsetof(CairoBuffer, base));
}

void destroyBuffer(wlr_buffer* buffer) {
	CairoBuffer* self = fromBuffer(buffer);
	wlr_buffer_finish(buffer);
	cairo_surface_destroy(self->surface);
	delete self;
}

bool beginAccess(wlr_buffer* buffer, std::uint32_t flags, void** data,
		std::uint32_t* format, std::size_t* stride) {
	if ((flags & WLR_BUFFER_DATA_PTR_ACCESS_WRITE) != 0U) return false;
	CairoBuffer* self = fromBuffer(buffer);
	*data = cairo_image_surface_get_data(self->surface);
	*format = drmFormatArgb8888;
	*stride = static_cast<std::size_t>(
		cairo_image_surface_get_stride(self->surface));
	return true;
}

void endAccess(wlr_buffer* buffer) {
	static_cast<void>(buffer);
}

const wlr_buffer_impl cairoBufferImpl = {
	.destroy = destroyBuffer,
	.get_dmabuf = nullptr,
	.get_shm = nullptr,
	.begin_data_ptr_access = beginAccess,
	.end_data_ptr_access = endAccess,
};

} // namespace

wlr_buffer* createCairoBuffer(int width, int height,
		const std::function<void(cairo_t*)>& draw) {
	if (width <= 0 || height <= 0) return nullptr;
	cairo_surface_t* surface =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
	if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
		cairo_surface_destroy(surface);
		return nullptr;
	}
	cairo_t* cr = cairo_create(surface);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	draw(cr);
	cairo_destroy(cr);
	cairo_surface_flush(surface);

	auto* buffer = new (std::nothrow) CairoBuffer{};
	if (!buffer) {
		cairo_surface_destroy(surface);
		return nullptr;
	}
	buffer->surface = surface;
	wlr_buffer_init(&buffer->base, &cairoBufferImpl, width, height);
	return &buffer->base;
}

} // namespace pane
