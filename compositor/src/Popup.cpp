// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Popup.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {
namespace {

wlr_scene_tree* parentTree(wlr_surface* surface) {
	if (!surface) return nullptr;
	surface = wlr_surface_get_root_surface(surface);
	if (auto* xdg = wlr_xdg_surface_try_from_wlr_surface(surface)) {
		return static_cast<wlr_scene_tree*>(xdg->data);
	}
	if (auto* layer = wlr_layer_surface_v1_try_from_wlr_surface(surface)) {
		return static_cast<wlr_scene_tree*>(layer->data);
	}
	return nullptr;
}

}

Popup::Popup(Server& server, wlr_xdg_popup* popup) noexcept
	: server_{server}, popup_{popup},
	  commitListener_{this, &Popup::handleCommit},
	  repositionListener_{this, &Popup::handleReposition},
	  destroyListener_{this, &Popup::handleDestroy} {}

std::unique_ptr<Popup> Popup::create(Server& server, wlr_xdg_popup* popup) {
	auto item = std::unique_ptr<Popup>{new Popup{server, popup}};
	item->commitListener_.connect(popup->base->surface->events.commit);
	item->repositionListener_.connect(popup->events.reposition);
	item->destroyListener_.connect(popup->events.destroy);
	return item;
}

Popup::~Popup() {
	commitListener_.disconnect();
	repositionListener_.disconnect();
	destroyListener_.disconnect();
	if (popup_) popup_->base->data = nullptr;
	if (sceneTree_) wlr_scene_node_destroy(&sceneTree_->node);
}

bool Popup::createScene() {
	// A layer-shell popup may acquire its parent after get_popup, before commit.
	auto* parent = parentTree(popup_->parent);
	if (!parent) return false;
	sceneTree_ = wlr_scene_xdg_surface_create(parent, popup_->base);
	if (!sceneTree_) return false;
	popup_->base->data = sceneTree_;
	return true;
}

void Popup::configure() {
	if (!popup_->base->initialized) return;
	wlr_surface* root = popup_->parent;
	while (root) {
		auto* parent = wlr_xdg_popup_try_from_wlr_surface(root);
		if (!parent) break;
		root = parent->parent;
	}
	if (auto* tree = parentTree(root)) {
		int x = 0, y = 0;
		if (wlr_scene_node_coords(&tree->node, &x, &y)) {
			int width = 0, height = 0;
			if (auto* xdg = wlr_xdg_surface_try_from_wlr_surface(root)) {
				width = xdg->geometry.width;
				height = xdg->geometry.height;
				// Unconstrain expects root surface coordinates, not geometry coordinates.
				x -= xdg->geometry.x;
				y -= xdg->geometry.y;
			} else {
				width = root->current.width;
				height = root->current.height;
			}
			auto* output = wlr_output_layout_output_at(server_.outputLayout(),
				x + width / 2.0, y + height / 2.0);
			wlr_box area = server_.placementArea(output);
			area.x -= x;
			area.y -= y;
			if (area.width > 0 && area.height > 0) wlr_xdg_popup_unconstrain_from_box(popup_, &area);
		}
	}
	wlr_xdg_surface_schedule_configure(popup_->base);
}

void Popup::handleCommit(wl_listener* listener, void*) {
	auto& popup = SignalListener::owner<Popup>(listener);
	if (!popup.popup_->base->initial_commit) return;
	if (!popup.sceneTree_ && !popup.createScene()) {
		wlr_log(WLR_ERROR, "Cannot attach XDG popup to its parent scene");
		wlr_xdg_popup_destroy(popup.popup_);
		return;
	}
	popup.configure();
}

void Popup::handleReposition(wl_listener* listener, void*) {
	SignalListener::owner<Popup>(listener).configure();
}

void Popup::handleDestroy(wl_listener* listener, void*) {
	auto& popup = SignalListener::owner<Popup>(listener);
	Server& server = popup.server_;
	popup.popup_->base->data = nullptr;
	// The XDG scene helper owns this node and destroys it with the surface.
	popup.sceneTree_ = nullptr;
	popup.popup_ = nullptr;
	server.removePopup(popup);
}

} // namespace pane
