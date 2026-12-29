// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Touch.hpp"

#include "pane/Cursor.hpp"
#include "pane/SceneSurfaceOrigin.hpp"
#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Shortcuts.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/XwaylandTitleBar.hpp"
#include "pane/XwaylandView.hpp"

namespace pane {

Touch::Touch(Server& server, wlr_input_device* device) noexcept
	: server_{server}, device_{device},
	  downListener_{this, &Touch::handleDown},
	  motionListener_{this, &Touch::handleMotion},
	  upListener_{this, &Touch::handleUp},
	  cancelListener_{this, &Touch::handleCancel},
	  destroyListener_{this, &Touch::handleDestroy} {}

std::unique_ptr<Touch> Touch::create(Server& server, wlr_input_device* device) {
	auto touch = std::unique_ptr<Touch>{new Touch{server, device}};
	auto* cursor = server.cursor().handle();
	touch->downListener_.connect(cursor->events.touch_down);
	touch->motionListener_.connect(cursor->events.touch_motion);
	touch->upListener_.connect(cursor->events.touch_up);
	touch->cancelListener_.connect(cursor->events.touch_cancel);
	touch->destroyListener_.connect(device->events.destroy);
	server.cursor().attach(device);
	return touch;
}

std::unique_ptr<Touch> Touch::createRemote(Server& server) {
	return std::unique_ptr<Touch>{new Touch{server, nullptr}};
}

bool Touch::isOwnEvent(const void* touch) const noexcept {
	return touch == wlr_touch_from_input_device(device_);
}

Touch::~Touch() {
	cancelAll();
}

void Touch::cancelTitleBarPoints() noexcept {
	auto& cursor = server_.cursor();
	cursor.titlebarInput().forgetDevice(this);
	for (const auto& [localId, point] : titleBarPoints_) {
		static_cast<void>(localId);
		if (cursor.touchDriver() == point.seatId) cursor.cancelTouchGrab();
	}
	titleBarPoints_.clear();
}

bool Touch::beginTitleBarPoint(std::int32_t touchId, double lx, double ly,
		std::uint32_t timeMs) {
	auto& cursor = server_.cursor();
	XwaylandTitleBar::Part part = XwaylandTitleBar::Part::None;
	XwaylandView* view = cursor.titleBarAt(lx, ly, part);
	if (!view) return false;
	const auto seatId = server_.allocateTouchId();
	titleBarPoints_.emplace(touchId, TitleBarPoint{seatId, lx, ly});
	view->focus(view->surface());
	if (part == XwaylandTitleBar::Part::Drag) {
		cursor.beginTouchInteractive(*view, CursorMode::Move, 0, lx, ly,
			seatId, 0);
	} else {
		cursor.titlebarInput().press({this, touchId}, view, part, lx, ly, timeMs);
	}
	return true;
}

void Touch::cancelAll() {
	for (const auto& [localId, seatId] : points_) {
		static_cast<void>(localId);
		if (server_.cursor().touchDriver() == seatId) {
			server_.cursor().cancelTouchGrab();
		}
		server_.forgetTouchPoint(seatId);
	}
	cancelPoints();
	cancelTitleBarPoints();
}

void Touch::cancelPoints() {
	for (const auto& [localId, seatId] : points_) {
		static_cast<void>(localId);
		if (auto* point = wlr_seat_touch_get_point(server_.seat(), seatId)) {
			// Wayland cancellation applies to all contacts belonging to a client.
			wlr_seat_touch_notify_cancel(server_.seat(), point->client);
		}
	}
	points_.clear();
}

void Touch::handleDown(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	auto& event = *static_cast<wlr_touch_down_event*>(data);
	if (!touch.isOwnEvent(event.touch)) return;
	double lx = 0.0, ly = 0.0;
	touch.server_.cursor().absoluteToLayout(touch.device_, event.x, event.y, lx, ly);
	touch.down(event.touch_id, lx, ly, event.time_msec);
}

void Touch::down(std::int32_t id, double lx, double ly, std::uint32_t timeMs) {
	if (points_.contains(id) || titleBarPoints_.contains(id)) return;
	// A touch while Win is held must not open the launcher on release.
	server_.shortcuts().cancelModifierOnly();
	server_.cursor().titlebarInput().down({this, id});
	// Screens are off: the touch only wakes them. No client or button
	// receives the motion or up events either.
	if (server_.powerManager().wakeOnInput()) {
		return;
	}
	double sx = 0.0, sy = 0.0;
	wlr_surface* surface = nullptr;
	View* view = server_.cursor().viewAt(lx, ly, surface, sx, sy);
	wlr_log(WLR_DEBUG, "Touch down on %s layout (%.1f,%.1f) surface (%.1f,%.1f)%s",
		device_ ? (device_->name ? device_->name : "(unnamed)") : "EIS",
		lx, ly, sx, sy, surface ? "" : " (no surface)");
	if (XwaylandManager* xwayland = server_.xwayland();
			!server_.sessionLocked() && xwayland && !XwaylandManager::isXwaylandSurface(surface)) {
		// Same as Cursor::sendPressToXwaylandMenu(): an open X11 menu gets
		// a touch outside every X11 window, so the app can close it.
		double mx = 0.0;
		double my = 0.0;
		if (wlr_surface* menu = xwayland->outsidePressTarget(lx, ly, mx, my)) {
			surface = menu;
			sx = mx;
			sy = my;
			view = nullptr;
		}
	}
	if (!surface) {
		if (!server_.sessionLocked()) beginTitleBarPoint(id, lx, ly, timeMs);
		return;
	}
	const auto seatId = server_.allocateTouchId();
	const auto serial = wlr_seat_touch_notify_down(server_.seat(),
		surface, timeMs, seatId, sx, sy);
	auto* point = wlr_seat_touch_get_point(server_.seat(), seatId);
	if (!point) {
		return;
	}
	points_.emplace(id, seatId);
	server_.rememberTouchPress(serial, point->client, seatId, lx, ly);
	server_.noteTouchPoint(seatId, point->client, lx, ly);
	if (view) {
		view->focus(view->surface());
	} else {
		server_.focusSurface(surface);
	}
}

void Touch::handleMotion(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	auto& event = *static_cast<wlr_touch_motion_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	double lx = 0.0, ly = 0.0;
	touch.server_.cursor().absoluteToLayout(touch.device_, event.x, event.y, lx, ly);
	touch.motion(event.touch_id, lx, ly, event.time_msec);
}

void Touch::motion(std::int32_t id, double lx, double ly, std::uint32_t timeMs) {
	if (const auto bar = titleBarPoints_.find(id); bar != titleBarPoints_.end()) {
		bar->second.lx = lx;
		bar->second.ly = ly;
		auto& cursor = server_.cursor();
		if (cursor.touchDriver() == bar->second.seatId) {
			cursor.driveTouchGrab(lx, ly, timeMs);
		} else {
			XwaylandTitleBar::Part part;
			auto* view = cursor.titleBarAt(lx, ly, part);
			cursor.titlebarInput().move({this, id}, view, part, lx, ly);
		}
		return;
	}
	server_.powerManager().noteActivity();
	const auto iterator = points_.find(id);
	if (iterator == points_.end()) {
		return;
	}
	if (server_.cursor().touchDriver() == iterator->second) {
		// The finger drives a compositor move/resize. The client lost this
		// touch when the grab began (xdg_toplevel.move/resize), and the
		// window may be hidden behind its restore animation, so nothing
		// below applies: only the grab follows the finger.
		server_.cursor().driveTouchGrab(lx, ly, timeMs);
		return;
	}
	auto* point = wlr_seat_touch_get_point(server_.seat(), iterator->second);
	if (!point || !point->surface) {
		return;
	}
	// Use the surface the contact started on rather than hit-testing again:
	// a contact stays with it, even outside its bounds or under another view.
	double ox = 0.0, oy = 0.0;
	if (!sceneSurfaceOrigin(server_.scene()->tree.node, point->surface,
			ox, oy)) {
		wlr_seat_touch_notify_cancel(server_.seat(), point->client);
		return;
	}
	// X11 surfaces take input in X pixels, which differ from layout
	// coordinates when Xwayland scaling is in effect.
	const double scale = server_.surfaceInputScale(point->surface);
	wlr_seat_touch_notify_motion(server_.seat(), timeMs,
		iterator->second, (lx - ox) * scale, (ly - oy) * scale);
	server_.noteTouchPoint(iterator->second, point->client, lx, ly);
}

void Touch::handleUp(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	auto& event = *static_cast<wlr_touch_up_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	touch.up(event.touch_id, event.time_msec);
}

void Touch::up(std::int32_t id, std::uint32_t timeMs) {
	auto& cursor = server_.cursor();
	const TitlebarInput::Contact contact{this, id};
	if (const auto bar = titleBarPoints_.find(id); bar != titleBarPoints_.end()) {
		const TitleBarPoint point = bar->second;
		titleBarPoints_.erase(bar);
		if (cursor.touchDriver() == point.seatId) {
			cursor.titlebarInput().end(contact);
			cursor.finishTouchGrab();
		} else {
			XwaylandTitleBar::Part part;
			auto* view = cursor.titleBarAt(point.lx, point.ly, part);
			const bool clicked = cursor.titlebarInput().release(contact, view, part,
				point.lx, point.ly, timeMs);
			cursor.titlebarInput().end(contact);
			if (clicked && view && !server_.sessionLocked())
				view->pressTitleBarButton(part);
		}
		return;
	}
	cursor.titlebarInput().end(contact);
	server_.powerManager().noteActivity();
	const auto iterator = points_.find(id);
	if (iterator != points_.end()) {
		const std::int32_t seatId = iterator->second;
		if (wlr_seat_touch_get_point(server_.seat(), seatId)) {
			wlr_seat_touch_notify_up(server_.seat(), timeMs, seatId);
		}
		points_.erase(iterator);
		server_.forgetTouchPoint(seatId);
		if (cursor.touchDriver() == seatId) {
			cursor.finishTouchGrab();
		}
	}
}

void Touch::handleCancel(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	const auto& event = *static_cast<wlr_touch_cancel_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	touch.cancel(event.touch_id);
}

void Touch::cancel(std::int32_t id) {
	auto& cursor = server_.cursor();
	cursor.titlebarInput().end({this, id});
	if (const auto bar = titleBarPoints_.find(id); bar != titleBarPoints_.end()) {
		if (cursor.touchDriver() == bar->second.seatId) cursor.cancelTouchGrab();
		titleBarPoints_.erase(bar);
		return;
	}
	const auto iterator = points_.find(id);
	if (iterator == points_.end()) {
		return;
	}
	const std::int32_t seatId = iterator->second;
	if (auto* point = wlr_seat_touch_get_point(server_.seat(), seatId)) {
		wlr_seat_touch_notify_cancel(server_.seat(), point->client);
	}
	if (cursor.touchDriver() == seatId) {
		cursor.cancelTouchGrab();
	}
	// wl_touch.cancel invalidates all client points, but the device or
	// EIS sender cancelled only this ID. Drop dead client mappings, not
	// the other fingers in TitlebarInput: their own up/cancel ends them.
	// A grab driver lost its client point when the grab began, but
	// keeps its mapping so its touch-up ends the grab.
	const auto driver = cursor.touchDriver();
	for (auto it = points_.begin(); it != points_.end();) {
		if (driver != it->second &&
				!wlr_seat_touch_get_point(server_.seat(), it->second)) {
			server_.forgetTouchPoint(it->second);
			it = points_.erase(it);
		} else {
			++it;
		}
	}
}

void Touch::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& touch = SignalListener::owner<Touch>(listener);
	touch.server_.removeTouch(touch);
}

} // namespace pane
