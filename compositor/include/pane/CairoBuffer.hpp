// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <functional>

struct wlr_buffer;
typedef struct _cairo cairo_t;

namespace pane {

// Draws an image with cairo and wraps it in a read-only wlr_buffer that the
// scene can show (wlr_scene_buffer_create). `width`/`height` are buffer
// pixels; `draw` gets a cairo context already cleared to transparent.
// The returned buffer holds one producer reference: pass it to the scene,
// then release it with wlr_buffer_drop(). Returns nullptr on failure.
wlr_buffer* createCairoBuffer(int width, int height,
	const std::function<void(cairo_t*)>& draw);

} // namespace pane
