#include "pane/Touch.hpp"

#include "pane/Cursor.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandTitleBar.hpp"
#include "pane/XwaylandView.hpp"

namespace pane {
namespace {

// Look up the original surface rather than hit-testing again: a contact stays
// with the surface it started on, even outside its bounds or under another view.
bool surfaceOrigin(wlr_scene_node& node, wlr_surface* surface,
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
			if (surfaceOrigin(*child, surface, x, y)) {
				return true;
			}
		}
	}
	return false;
}

} // namespace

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

bool Touch::isOwnEvent(const void* touch) const noexcept {
	return touch == wlr_touch_from_input_device(device_);
}

Touch::~Touch() {
	for (const auto& [localId, seatId] : points_) {
		static_cast<void>(localId);
		server_.forgetTouchPoint(seatId);
	}
	cancelPoints();
	cancelTitleBarPoints();
}

void Touch::cancelTitleBarPoints() noexcept {
	auto& cursor = server_.cursor();
	for (const auto& [localId, point] : titleBarPoints_) {
		static_cast<void>(localId);
		if (cursor.touchDriver() == point.seatId) cursor.cancelTouchGrab();
		cursor.cancelTouchTitleBar(point.seatId);
	}
	titleBarPoints_.clear();
}

bool Touch::beginTitleBarPoint(std::int32_t touchId, double lx, double ly) {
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
		cursor.pressTouchTitleBar(seatId, *view, part);
	}
	return true;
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
	if (!touch.isOwnEvent(event.touch) ||
		touch.points_.contains(event.touch_id) ||
		touch.titleBarPoints_.contains(event.touch_id)) {
		return;
	}
	double lx = 0.0, ly = 0.0, sx = 0.0, sy = 0.0;
	touch.server_.cursor().absoluteToLayout(touch.device_, event.x, event.y, lx, ly);
	wlr_surface* surface = nullptr;
	View* view = touch.server_.cursor().viewAt(lx, ly, surface, sx, sy);
	wlr_log(WLR_DEBUG, "Touch down on %s at (%.3f,%.3f) -> layout (%.1f,%.1f) surface (%.1f,%.1f)%s",
		touch.device_->name ? touch.device_->name : "(unnamed)", event.x,
		event.y, lx, ly, sx, sy, surface ? "" : " (no surface)");
	if (!surface) {
		touch.beginTitleBarPoint(event.touch_id, lx, ly);
		return;
	}
	const auto seatId = touch.server_.allocateTouchId();
	const auto serial = wlr_seat_touch_notify_down(touch.server_.seat(),
		surface, event.time_msec, seatId, sx, sy);
	auto* point = wlr_seat_touch_get_point(touch.server_.seat(), seatId);
	if (!point) {
		return;
	}
	touch.points_.emplace(event.touch_id, seatId);
	touch.server_.rememberTouchPress(serial, point->client, seatId, lx, ly);
	touch.server_.noteTouchPoint(seatId, point->client, lx, ly);
	if (view) {
		view->focus(view->surface());
	} else {
		touch.server_.focusSurface(surface);
	}
}

void Touch::handleMotion(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	auto& event = *static_cast<wlr_touch_motion_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	if (const auto bar = touch.titleBarPoints_.find(event.touch_id);
			bar != touch.titleBarPoints_.end()) {
		double lx = 0.0, ly = 0.0;
		touch.server_.cursor().absoluteToLayout(touch.device_, event.x,
			event.y, lx, ly);
		bar->second.lx = lx;
		bar->second.ly = ly;
		if (touch.server_.cursor().touchDriver() == bar->second.seatId) {
			touch.server_.cursor().driveTouchGrab(lx, ly, event.time_msec);
		}
		return;
	}
	const auto iterator = touch.points_.find(event.touch_id);
	if (iterator == touch.points_.end()) {
		return;
	}
	auto* point = wlr_seat_touch_get_point(touch.server_.seat(), iterator->second);
	if (!point || !point->surface) {
		return;
	}
	double ox = 0.0, oy = 0.0;
	if (!surfaceOrigin(touch.server_.scene()->tree.node, point->surface, ox, oy)) {
		wlr_seat_touch_notify_cancel(touch.server_.seat(), point->client);
		return;
	}
	double lx = 0.0, ly = 0.0;
	touch.server_.cursor().absoluteToLayout(touch.device_, event.x, event.y, lx, ly);
	// X11 surfaces take input in X pixels, which differ from layout
	// coordinates when Xwayland scaling is in effect.
	const double scale = touch.server_.surfaceInputScale(point->surface);
	wlr_seat_touch_notify_motion(touch.server_.seat(), event.time_msec,
		iterator->second, (lx - ox) * scale, (ly - oy) * scale);
	touch.server_.noteTouchPoint(iterator->second, point->client, lx, ly);
	if (touch.server_.cursor().touchDriver() == iterator->second) {
		touch.server_.cursor().driveTouchGrab(lx, ly, event.time_msec);
	}
}

void Touch::handleUp(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	auto& event = *static_cast<wlr_touch_up_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	if (const auto bar = touch.titleBarPoints_.find(event.touch_id);
			bar != touch.titleBarPoints_.end()) {
		const TitleBarPoint point = bar->second;
		touch.titleBarPoints_.erase(bar);
		auto& cursor = touch.server_.cursor();
		if (cursor.touchDriver() == point.seatId) {
			cursor.finishTouchGrab();
		} else {
			cursor.releaseTouchTitleBar(point.seatId, point.lx, point.ly);
		}
		return;
	}
	const auto iterator = touch.points_.find(event.touch_id);
	if (iterator != touch.points_.end()) {
		const std::int32_t seatId = iterator->second;
		if (wlr_seat_touch_get_point(touch.server_.seat(), seatId)) {
			wlr_seat_touch_notify_up(touch.server_.seat(), event.time_msec,
				seatId);
		}
		touch.points_.erase(iterator);
		touch.server_.forgetTouchPoint(seatId);
		if (touch.server_.cursor().touchDriver() == seatId) {
			touch.server_.cursor().finishTouchGrab();
		}
	}
}

void Touch::handleCancel(wl_listener* listener, void* data) {
	auto& touch = SignalListener::owner<Touch>(listener);
	const auto& event = *static_cast<wlr_touch_cancel_event*>(data);
	if (!touch.isOwnEvent(event.touch)) {
		return;
	}
	if (const auto bar = touch.titleBarPoints_.find(event.touch_id);
			bar != touch.titleBarPoints_.end()) {
		auto& cursor = touch.server_.cursor();
		if (cursor.touchDriver() == bar->second.seatId) cursor.cancelTouchGrab();
		cursor.cancelTouchTitleBar(bar->second.seatId);
		touch.titleBarPoints_.erase(bar);
		return;
	}
	const auto iterator = touch.points_.find(event.touch_id);
	if (iterator == touch.points_.end()) {
		return;
	}
	const std::int32_t seatId = iterator->second;
	if (auto* point = wlr_seat_touch_get_point(touch.server_.seat(), seatId)) {
		wlr_seat_touch_notify_cancel(touch.server_.seat(), point->client);
	}
	if (touch.server_.cursor().touchDriver() == seatId) {
		touch.server_.cursor().cancelTouchGrab();
	}
	// A client cancellation also invalidates its other contacts. Drop their
	// mappings without affecting contacts owned by other clients.
	for (auto it = touch.points_.begin(); it != touch.points_.end();) {
		if (!wlr_seat_touch_get_point(touch.server_.seat(), it->second)) {
			touch.server_.forgetTouchPoint(it->second);
			it = touch.points_.erase(it);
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
