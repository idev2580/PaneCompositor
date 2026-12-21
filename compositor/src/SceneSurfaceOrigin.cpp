// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SceneSurfaceOrigin.hpp"

#include "pane/Wlroots.hpp"

namespace pane {

bool sceneSurfaceOrigin(wlr_scene_node& node, wlr_surface* surface,
		double& x, double& y) {
	if (!node.enabled) {
		return false;
	}
	if (node.type == WLR_SCENE_NODE_BUFFER) {
		auto* sceneSurface = wlr_scene_surface_try_from_buffer(
			wlr_scene_buffer_from_node(&node));
		if (!sceneSurface || sceneSurface->surface != surface) {
			return false;
		}
		int nx = 0;
		int ny = 0;
		if (!wlr_scene_node_coords(&node, &nx, &ny)) {
			return false;
		}
		x = nx;
		y = ny;
		return true;
	}
	if (node.type == WLR_SCENE_NODE_TREE) {
		wlr_scene_node* child;
		wl_list_for_each(child, &wlr_scene_tree_from_node(&node)->children, link) {
			if (sceneSurfaceOrigin(*child, surface, x, y)) {
				return true;
			}
		}
	}
	return false;
}

} // namespace pane
