// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandUnmanaged.hpp"

#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/XwaylandSceneSurface.hpp"

extern "C" {
#include <wlr/xwayland/xwayland.h>
}

#include <cmath>

namespace pane {

XwaylandUnmanaged::XwaylandUnmanaged(Server& server, XwaylandManager& manager,
		wlr_xwayland_surface* surface) noexcept
	: server_{server}, manager_{manager}, xsurface_{surface},
	  destroyListener_{this, &XwaylandUnmanaged::handleDestroy},
	  associateListener_{this, &XwaylandUnmanaged::handleAssociate},
	  dissociateListener_{this, &XwaylandUnmanaged::handleDissociate},
	  mapListener_{this, &XwaylandUnmanaged::handleMap},
	  unmapListener_{this, &XwaylandUnmanaged::handleUnmap},
	  requestConfigureListener_{this,
		  &XwaylandUnmanaged::handleRequestConfigure},
	  setGeometryListener_{this, &XwaylandUnmanaged::handleSetGeometry},
	  setOverrideRedirectListener_{this,
		  &XwaylandUnmanaged::handleSetOverrideRedirect} {}

std::unique_ptr<XwaylandUnmanaged> XwaylandUnmanaged::create(Server& server,
		XwaylandManager& manager, wlr_xwayland_surface* surface) {
	auto self = std::unique_ptr<XwaylandUnmanaged>{
		new XwaylandUnmanaged{server, manager, surface}};
	return self->initialize() ? std::move(self) : nullptr;
}

bool XwaylandUnmanaged::initialize() {
	tree_ = wlr_scene_tree_create(server_.unmanagedTree());
	if (!tree_) return false;
	wlr_scene_node_set_enabled(&tree_->node, false);
	destroyListener_.connect(xsurface_->events.destroy);
	associateListener_.connect(xsurface_->events.associate);
	dissociateListener_.connect(xsurface_->events.dissociate);
	requestConfigureListener_.connect(xsurface_->events.request_configure);
	setGeometryListener_.connect(xsurface_->events.set_geometry);
	setOverrideRedirectListener_.connect(
		xsurface_->events.set_override_redirect);
	updatePosition();
	if (xsurface_->surface) associate();
	return true;
}

XwaylandUnmanaged::~XwaylandUnmanaged() {
	// Rebuilt as a managed window (reclassify) while mapped.
	if (mapped_) onUnmap();
	destroyListener_.disconnect();
	associateListener_.disconnect();
	dissociateListener_.disconnect();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	requestConfigureListener_.disconnect();
	setGeometryListener_.disconnect();
	setOverrideRedirectListener_.disconnect();
	content_.reset();
	if (tree_) wlr_scene_node_destroy(&tree_->node);
}

void XwaylandUnmanaged::handleScaleChange() {
	if (content_) content_->setScale(manager_.scale());
	updatePosition();
}

void XwaylandUnmanaged::updatePosition() {
	wlr_scene_node_set_position(&tree_->node,
		static_cast<int>(std::lround(manager_.toLayout(xsurface_->x))),
		static_cast<int>(std::lround(manager_.toLayout(xsurface_->y))));
}

void XwaylandUnmanaged::associate() {
	content_ = XwaylandSceneSurface::create(tree_, xsurface_->surface,
		manager_.scale());
	if (!content_) {
		wlr_log(WLR_ERROR, "Failed to show an X11 menu in the scene");
	}
	mapListener_.connect(xsurface_->surface->events.map);
	unmapListener_.connect(xsurface_->surface->events.unmap);
	if (xsurface_->surface->mapped) onMap();
}

void XwaylandUnmanaged::dissociate() {
	if (mapped_) onUnmap();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	content_.reset();
}

void XwaylandUnmanaged::onMap() {
	if (mapped_) return;
	mapped_ = true;
	updatePosition();
	wlr_scene_node_raise_to_top(&tree_->node);
	wlr_scene_node_set_enabled(&tree_->node, true);
	if (wlr_xwayland_surface_override_redirect_wants_focus(xsurface_)) {
		server_.focusSurface(xsurface_->surface);
	}
}

bool XwaylandUnmanaged::takesOutsidePress() const noexcept {
	if (!mapped_ || !xsurface_ || !xsurface_->surface) return false;
	for (const auto type : {WLR_XWAYLAND_NET_WM_WINDOW_TYPE_TOOLTIP,
			WLR_XWAYLAND_NET_WM_WINDOW_TYPE_NOTIFICATION,
			WLR_XWAYLAND_NET_WM_WINDOW_TYPE_DND}) {
		if (wlr_xwayland_surface_has_window_type(xsurface_, type)) return false;
	}
	return true;
}

wlr_surface* XwaylandUnmanaged::surface() const noexcept {
	return xsurface_ ? xsurface_->surface : nullptr;
}

void XwaylandUnmanaged::onUnmap() {
	if (!mapped_) return;
	mapped_ = false;
	wlr_scene_node_set_enabled(&tree_->node, false);
	// Give the keyboard back to a window when this menu had it.
	if (xsurface_->surface &&
			server_.seat()->keyboard_state.focused_surface ==
				xsurface_->surface) {
		View* parent = xsurface_->parent && xsurface_->parent->surface
			? server_.viewForSurface(xsurface_->parent->surface)
			: nullptr;
		if (parent && parent->mapped() && !parent->minimized()) {
			wlr_seat_keyboard_notify_clear_focus(server_.seat());
			parent->focus(parent->surface());
		} else {
			server_.clearFocus();
		}
	}
}

void XwaylandUnmanaged::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<XwaylandUnmanaged>(listener);
	self.dissociate();
	// Destroys `self`; the destructor disconnects every listener, which
	// wlroots requires before it frees the surface.
	self.manager_.removeUnmanaged(self);
}

void XwaylandUnmanaged::handleAssociate(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandUnmanaged>(listener).associate();
}

void XwaylandUnmanaged::handleDissociate(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandUnmanaged>(listener).dissociate();
}

void XwaylandUnmanaged::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandUnmanaged>(listener).onMap();
}

void XwaylandUnmanaged::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandUnmanaged>(listener).onUnmap();
}

void XwaylandUnmanaged::handleRequestConfigure(wl_listener* listener,
		void* data) {
	auto& self = SignalListener::owner<XwaylandUnmanaged>(listener);
	auto* event = static_cast<wlr_xwayland_surface_configure_event*>(data);
	wlr_xwayland_surface_configure(self.xsurface_, event->x, event->y,
		event->width, event->height);
	self.updatePosition();
}

void XwaylandUnmanaged::handleSetGeometry(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandUnmanaged>(listener).updatePosition();
}

void XwaylandUnmanaged::handleSetOverrideRedirect(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<XwaylandUnmanaged>(listener);
	// Destroys this object: nothing may touch `self` afterwards.
	self.manager_.reclassify(self.xsurface_);
}

} // namespace pane
