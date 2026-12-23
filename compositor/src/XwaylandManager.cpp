// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandManager.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandOutputs.hpp"
#include "pane/XwaylandSceneSurface.hpp"
#include "pane/XwaylandUnmanaged.hpp"
#include "pane/XwaylandView.hpp"

extern "C" {
#include <wlr/xcursor.h>
#include <wlr/xwayland/server.h>
#include <wlr/xwayland/shell.h>
#include <wlr/xwayland/xwayland.h>
#include <xcb/xcb.h>
}

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <unistd.h>

namespace pane {
namespace {

// wlroots runs $WLR_XWAYLAND when set, otherwise the Xwayland it was built
// against (found through PATH when that is a bare name). Without the binary
// the lazily started server would only fail once an X11 client connects,
// so check first and run without X11 instead.
bool xwaylandAvailable() {
	if (const char* path = std::getenv("WLR_XWAYLAND"); path && *path) {
		return ::access(path, X_OK) == 0;
	}
	const char* pathList = std::getenv("PATH");
	std::string_view directories = pathList ? pathList : "/usr/bin:/bin";
	while (!directories.empty()) {
		const auto colon = directories.find(':');
		const std::string_view directory = directories.substr(0, colon);
		if (!directory.empty()) {
			const std::string candidate = std::string{directory} + "/Xwayland";
			if (::access(candidate.c_str(), X_OK) == 0) return true;
		}
		if (colon == std::string_view::npos) break;
		directories.remove_prefix(colon + 1);
	}
	return false;
}

} // namespace

XwaylandManager::XwaylandManager(Server& server, bool scaleApps) noexcept
	: server_{server}, scaleApps_{scaleApps},
	  newSurfaceListener_{this, &XwaylandManager::handleNewSurface},
	  readyListener_{this, &XwaylandManager::handleReady} {}

std::unique_ptr<XwaylandManager> XwaylandManager::create(Server& server,
		bool scaleApps) {
	if (!xwaylandAvailable()) {
		wlr_log(WLR_INFO, "Xwayland not found; X11 applications are disabled");
		return nullptr;
	}
	auto manager = std::unique_ptr<XwaylandManager>{
		new XwaylandManager{server, scaleApps}};
	return manager->initialize() ? std::move(manager) : nullptr;
}

bool XwaylandManager::initialize() {
	scale_ = wantedScale();
	outputs_ = XwaylandOutputs::create(server_, scale_);
	if (!outputs_) {
		wlr_log(WLR_ERROR, "Failed to create the Xwayland xdg-output global");
		return false;
	}
	outputsGlobal_ = outputs_->global();
	// Lazy: the Xwayland process starts when the first X11 client connects.
	xwayland_ = wlr_xwayland_create(server_.display(), server_.compositor(),
		true);
	if (!xwayland_) {
		wlr_log(WLR_ERROR, "Failed to set up Xwayland");
		return false;
	}
	wlr_xwayland_set_seat(xwayland_, server_.seat());
	newSurfaceListener_.connect(xwayland_->events.new_surface);
	readyListener_.connect(xwayland_->events.ready);
	xcursorManager_ = wlr_xcursor_manager_create(nullptr, 24);
	// Kept by wlroots until the X11 window manager is up.
	updateCursor();
	wlr_log(WLR_INFO, "Xwayland listening on DISPLAY=%s (X11 scale %.2f)",
		xwayland_->display_name, scale_);
	return true;
}

XwaylandManager::~XwaylandManager() {
	newSurfaceListener_.disconnect();
	readyListener_.disconnect();
	if (xwayland_) {
		// Destroys every X11 surface; their objects remove themselves.
		wlr_xwayland_destroy(xwayland_);
		xwayland_ = nullptr;
	}
	unmanaged_.clear();
	// Destroy the Xwayland-only global while the filter still hides it, so
	// other clients get no global_remove for a global they never saw.
	outputs_.reset();
	outputsGlobal_ = nullptr;
	if (xcursorManager_) wlr_xcursor_manager_destroy(xcursorManager_);
}

const char* XwaylandManager::displayName() const noexcept {
	return xwayland_ ? xwayland_->display_name : nullptr;
}

double XwaylandManager::outputScale() const noexcept {
	double largest = 0.0;
	wlr_output_layout_output* entry = nullptr;
	wl_list_for_each(entry, &server_.outputLayout()->outputs, link) {
		if (entry->output && entry->output->enabled) {
			largest = std::max(largest,
				static_cast<double>(entry->output->scale));
		}
	}
	return largest > 0.0 ? largest : 1.0;
}

double XwaylandManager::wantedScale() const noexcept {
	return scaleApps_ ? 1.0 : outputScale();
}

void XwaylandManager::setScaleApps(bool scaleApps) {
	if (scaleApps_ == scaleApps) return;
	scaleApps_ = scaleApps;
	refresh();
}

void XwaylandManager::refresh() {
	const double wanted = wantedScale();
	if (wanted != scale_) {
		scale_ = wanted;
		applyScale();
	} else {
		outputs_->update();
		// Title bars follow the output scale even when X11's does not.
		for (XwaylandView* view : views_) view->handleScaleChange();
	}
	updateWorkarea();
}

void XwaylandManager::applyScale() {
	wlr_log(WLR_INFO, "X11 scale is now %.2f", scale_);
	// Xwayland first, so the X11 screen has its new size before windows
	// are configured into it.
	outputs_->setScale(scale_);
	for (XwaylandView* view : views_) view->handleScaleChange();
	for (const auto& surface : unmanaged_) surface->handleScaleChange();
	updateCursor();
	updateXftDpi();
}

int XwaylandManager::toX(double layout) const noexcept {
	return static_cast<int>(std::lround(layout * scale_));
}

double XwaylandManager::toLayout(int x) const noexcept {
	return x / scale_;
}

int XwaylandManager::toLayoutSize(int x) const noexcept {
	return XwaylandSceneSurface::toLayout(x, scale_);
}

wlr_surface* XwaylandManager::outsidePressTarget(double lx, double ly,
		double& sx, double& sy) const {
	// The topmost one: the last child of the unmanaged tree.
	wlr_scene_node* node = nullptr;
	wl_list_for_each_reverse(node, &server_.unmanagedTree()->children, link) {
		for (const auto& unmanaged : unmanaged_) {
			if (&unmanaged->tree()->node != node) continue;
			if (!unmanaged->takesOutsidePress()) break;
			int nx = 0;
			int ny = 0;
			if (!wlr_scene_node_coords(node, &nx, &ny)) break;
			sx = (lx - nx) * scale_;
			sy = (ly - ny) * scale_;
			return unmanaged->surface();
		}
	}
	return nullptr;
}

bool XwaylandManager::isXwaylandSurface(wlr_surface* surface) noexcept {
	return surface && wlr_xwayland_surface_try_from_wlr_surface(surface);
}

double XwaylandManager::inputScale(wlr_surface* surface) const noexcept {
	return surface && wlr_xwayland_surface_try_from_wlr_surface(surface)
		? scale_ : 1.0;
}

bool XwaylandManager::acceptsFocus(wlr_surface* surface) const noexcept {
	wlr_xwayland_surface* xsurface = surface
		? wlr_xwayland_surface_try_from_wlr_surface(surface) : nullptr;
	if (!xsurface || !xsurface->override_redirect) return true;
	return wlr_xwayland_surface_override_redirect_wants_focus(xsurface);
}

wlr_seat_client* XwaylandManager::seatClient() const noexcept {
	if (!xwayland_ || !xwayland_->server || !xwayland_->server->client) {
		return nullptr;
	}
	return wlr_seat_client_for_wl_client(server_.seat(),
		xwayland_->server->client);
}

XwaylandView* XwaylandManager::titleBarOwner(
		const wlr_scene_node* node) const noexcept {
	if (!node) return nullptr;
	for (XwaylandView* view : views_) {
		if (view->ownsTitleBar(node)) return view;
	}
	return nullptr;
}

void XwaylandManager::addView(XwaylandView& view) {
	views_.push_back(&view);
}

void XwaylandManager::forgetView(XwaylandView& view) {
	std::erase(views_, &view);
}

void XwaylandManager::removeUnmanaged(XwaylandUnmanaged& surface) {
	unmanaged_.remove_if(
		[&surface](const auto& item) { return item.get() == &surface; });
}

void XwaylandManager::reclassify(wlr_xwayland_surface* surface) {
	for (XwaylandView* view : views_) {
		if (view->xwaylandSurface() == surface) {
			server_.removeView(*view);
			break;
		}
	}
	unmanaged_.remove_if([surface](const auto& item) {
		return item->xwaylandSurface() == surface;
	});
	manage(surface);
}

void XwaylandManager::manage(wlr_xwayland_surface* surface) {
	if (surface->override_redirect) {
		if (auto unmanaged = XwaylandUnmanaged::create(server_, *this, surface)) {
			unmanaged_.push_back(std::move(unmanaged));
		} else {
			wlr_log(WLR_ERROR, "Failed to track an X11 override-redirect window");
		}
		return;
	}
	if (auto view = XwaylandView::create(server_, *this, surface)) {
		server_.addView(std::move(view));
	} else {
		wlr_log(WLR_ERROR, "Failed to manage an X11 window");
	}
}

void XwaylandManager::updateCursor() {
	if (!xwayland_ || !xcursorManager_) return;
	// Rootless Xwayland shows cursor surfaces at buffer scale 1, so the
	// image is drawn at its pixel size in layout units: load it at scale 1
	// to match the size of Wayland cursors.
	const float scale = 1.0F;
	if (!wlr_xcursor_manager_load(xcursorManager_, scale)) return;
	wlr_xcursor* cursor =
		wlr_xcursor_manager_get_xcursor(xcursorManager_, "default", scale);
	if (!cursor) {
		cursor = wlr_xcursor_manager_get_xcursor(xcursorManager_, "left_ptr",
			scale);
	}
	if (!cursor || cursor->image_count == 0) return;
	wlr_xcursor_image* image = cursor->images[0];
	wlr_xwayland_set_cursor(xwayland_, wlr_xcursor_image_get_buffer(image),
		static_cast<std::int32_t>(image->hotspot_x),
		static_cast<std::int32_t>(image->hotspot_y));
}

void XwaylandManager::updateWorkarea() {
	if (!xwayland_ || !xwayland_->xwm) return;
	// _NET_WORKAREA holds one area per desktop (wlroots documentation);
	// use the primary output's work area in X11 pixels.
	const wlr_box area = server_.placementArea();
	if (wlr_box_empty(&area)) return;
	const int x = toX(area.x);
	const int y = toX(area.y);
	const wlr_box workarea{x, y, toX(area.x + area.width) - x,
		toX(area.y + area.height) - y};
	wlr_xwayland_set_workareas(xwayland_, &workarea, 1);
}

void XwaylandManager::updateXftDpi() {
	if (!xwayland_ || !xwayland_->xwm || !xwayland_->display_name) {
		return;
	}
	wlr_log(WLR_INFO, "Connecting to %s to update Xft.dpi", xwayland_->display_name);
	xcb_connection_t* conn = xcb_connect(xwayland_->display_name, nullptr);
	if (!conn || xcb_connection_has_error(conn)) {
		wlr_log(WLR_ERROR, "Could not connect to Xwayland for Xft.dpi");
		if (conn) xcb_disconnect(conn);
		return;
	}
	const xcb_setup_t* setup = xcb_get_setup(conn);
	xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
	if (iter.rem > 0) {
		const xcb_window_t root = iter.data->root;
		std::string existing;
		xcb_get_property_cookie_t cookie = xcb_get_property(conn, 0, root,
			XCB_ATOM_RESOURCE_MANAGER, XCB_ATOM_STRING, 0, 16384);
		wlr_log(WLR_INFO, "Waiting for Xwayland RESOURCE_MANAGER reply");
		xcb_get_property_reply_t* reply =
			xcb_get_property_reply(conn, cookie, nullptr);
		if (!reply || reply->bytes_after != 0 ||
				(reply->type != XCB_ATOM_NONE &&
					(reply->type != XCB_ATOM_STRING || reply->format != 8))) {
			wlr_log(WLR_ERROR, "Incomplete Xwayland RESOURCE_MANAGER, keeping Xft.dpi");
			std::free(reply);
			xcb_disconnect(conn);
			return;
		}
		const int len = xcb_get_property_value_length(reply);
		if (len > 0) {
			existing.assign(static_cast<const char*>(xcb_get_property_value(reply)),
				static_cast<std::size_t>(len));
		}
		std::free(reply);
		std::string updated;
		std::size_t pos = 0;
		while (pos < existing.size()) {
			std::size_t end = existing.find('\n', pos);
			const std::size_t lineLen =
				end == std::string::npos ? existing.size() - pos : end - pos;
			const std::string_view line{existing.data() + pos, lineLen};
			if (!line.empty() && !line.starts_with("Xft.dpi:")) {
				updated.append(line);
				updated.push_back('\n');
			}
			if (end == std::string::npos) break;
			pos = end + 1;
		}
		const int dpi = std::max(48, static_cast<int>(std::lround(96.0 * scale_)));
		updated.append("Xft.dpi:\t");
		updated.append(std::to_string(dpi));
		updated.push_back('\n');
		xcb_change_property(conn, XCB_PROP_MODE_REPLACE, root,
			XCB_ATOM_RESOURCE_MANAGER, XCB_ATOM_STRING, 8,
			static_cast<std::uint32_t>(updated.size()), updated.data());
		if (xcb_flush(conn) > 0) {
			wlr_log(WLR_INFO, "Sent Xwayland Xft.dpi update to %d", dpi);
		} else {
			wlr_log(WLR_ERROR, "Failed to flush Xwayland Xft.dpi update");
		}
	}
	xcb_disconnect(conn);
}

bool XwaylandManager::allowsGlobal(
		const wl_client* client, const wl_global* global) const noexcept {
	return filterGlobal(client, global, const_cast<XwaylandManager*>(this));
}

bool XwaylandManager::filterGlobal(const wl_client* client,
		const wl_global* global, void* data) {
	const auto& self = *static_cast<const XwaylandManager*>(data);
	const bool isXwayland = self.xwayland_ && self.xwayland_->server &&
		client == self.xwayland_->server->client;
	// Xwayland gets the scaled xdg-output (XwaylandOutputs) instead of
	// wlroots' one; xwayland_shell_v1 is for Xwayland only, as wlroots'
	// documentation asks.
	if (self.outputsGlobal_ && global == self.outputsGlobal_) return isXwayland;
	if (self.xwayland_ && self.xwayland_->shell_v1 &&
			global == self.xwayland_->shell_v1->global) {
		return isXwayland;
	}
	if (const auto* manager = self.server_.xdgOutputManager();
			manager && global == manager->global) {
		return !isXwayland;
	}
	return true;
}

void XwaylandManager::handleNewSurface(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<XwaylandManager>(listener);
	self.manage(static_cast<wlr_xwayland_surface*>(data));
}

void XwaylandManager::handleReady(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<XwaylandManager>(listener);
	wlr_log(WLR_INFO, "Xwayland is ready on DISPLAY=%s",
		self.xwayland_->display_name);
	self.updateCursor();
	self.updateWorkarea();
	self.updateXftDpi();
}

} // namespace pane
