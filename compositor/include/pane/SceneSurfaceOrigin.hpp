// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

struct wlr_scene_node;
struct wlr_surface;

namespace pane {

// Finds the layout position of the scene buffer that shows `surface`,
// searching `node` and its enabled children. Used to keep sending input to
// the surface a contact or button press started on, even after it moved
// outside that surface's bounds. Returns false when no enabled buffer shows
// the surface.
bool sceneSurfaceOrigin(wlr_scene_node& node, wlr_surface* surface,
	double& x, double& y);

} // namespace pane
