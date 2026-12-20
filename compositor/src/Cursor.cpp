#include "pane/Cursor.hpp"

#include "pane/Server.hpp"
#include "pane/CursorShapeFallbacks.hpp"
#include "pane/PointerGestures.hpp"
#include "pane/Shortcuts.hpp"
#include "pane/MaximizePreview.hpp"
#include "pane/View.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/XwaylandView.hpp"
#include "pane/SceneSurfaceOrigin.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

#include <linux/input-event-codes.h>

namespace pane {
namespace {
constexpr double restoreDragDistance = 8.0;
// Height of the top-edge maximize trigger when no TopBar is reserved there;
// matches the shell bar height.
constexpr int topEdgeTrigger = 44;
}

Cursor::Cursor(Server& server) noexcept
	: server_{server},
	  motionListener_{this, &Cursor::handleMotion},
	  motionAbsoluteListener_{this, &Cursor::handleMotionAbsolute},
	  buttonListener_{this, &Cursor::handleButton},
	  axisListener_{this, &Cursor::handleAxis},
	  frameListener_{this, &Cursor::handleFrame},
	  touchFrameListener_{this, &Cursor::handleTouchFrame},
	  requestSetCursorListener_{this, &Cursor::handleRequestSetCursor},
	  requestSetShapeListener_{this, &Cursor::handleRequestSetShape} {}

std::unique_ptr<Cursor> Cursor::create(Server& server) {
	auto cursor = std::unique_ptr<Cursor>{new Cursor{server}};
	return cursor->initialize() ? std::move(cursor) : nullptr;
}

bool Cursor::initialize() {
	cursor_ = wlr_cursor_create();
	xcursorManager_ = wlr_xcursor_manager_create(nullptr, 24);
	shapeManager_ = wlr_cursor_shape_manager_v1_create(server_.display(), 2);
	if (!cursor_ || !xcursorManager_ || !shapeManager_) {
		return false;
	}
	maximizePreview_ = MaximizePreview::create(server_);
	if (!maximizePreview_) return false;
	gestures_ = PointerGestures::create(server_, *cursor_);
	if (!gestures_) {
		return false;
	}
	wlr_cursor_attach_output_layout(cursor_, server_.outputLayout());
	if (!wlr_xcursor_manager_load(xcursorManager_, 1.0F)) {
		return false;
	}
	wlr_cursor_set_xcursor(cursor_, xcursorManager_, "default");
	motionListener_.connect(cursor_->events.motion);
	motionAbsoluteListener_.connect(cursor_->events.motion_absolute);
	buttonListener_.connect(cursor_->events.button);
	axisListener_.connect(cursor_->events.axis);
	frameListener_.connect(cursor_->events.frame);
	touchFrameListener_.connect(cursor_->events.touch_frame);
	requestSetCursorListener_.connect(server_.seat()->events.request_set_cursor);
	requestSetShapeListener_.connect(shapeManager_->events.request_set_shape);
	return true;
}

Cursor::~Cursor() {
	maximizePreview_.reset();
	gestures_.reset();
	motionListener_.disconnect();
	motionAbsoluteListener_.disconnect();
	buttonListener_.disconnect();
	axisListener_.disconnect();
	frameListener_.disconnect();
	touchFrameListener_.disconnect();
	requestSetCursorListener_.disconnect();
	requestSetShapeListener_.disconnect();
	if (cursor_) {
		wlr_cursor_destroy(cursor_);
		cursor_ = nullptr;
	}
	if (xcursorManager_) {
		wlr_xcursor_manager_destroy(xcursorManager_);
		xcursorManager_ = nullptr;
	}
}

void Cursor::attach(wlr_input_device* device) {
	wlr_cursor_attach_input_device(cursor_, device);
}

void Cursor::mapInputToOutput(wlr_input_device* device, wlr_output* output) {
	wlr_cursor_map_input_to_output(cursor_, device, output);
}

void Cursor::absoluteToLayout(wlr_input_device* device, double x, double y,
		double& lx, double& ly) const {
	wlr_cursor_absolute_to_layout_coords(cursor_, device, x, y, &lx, &ly);
}

View* Cursor::viewAt(double lx, double ly, wlr_surface*& surface,
		double& sx, double& sy) const {
	wlr_scene_node* node = wlr_scene_node_at(&server_.scene()->tree.node,
		lx, ly, &sx, &sy);
	if (!node || node->type != WLR_SCENE_NODE_BUFFER) {
		return nullptr;
	}
	wlr_scene_surface* sceneSurface = wlr_scene_surface_try_from_buffer(
		wlr_scene_buffer_from_node(node));
	if (!sceneSurface) {
		return nullptr;
	}
	surface = sceneSurface->surface;
	return server_.viewForSurface(surface);
}

XwaylandView* Cursor::titleBarAt(double lx, double ly,
		XwaylandTitleBar::Part& part) const {
	part = XwaylandTitleBar::Part::None;
	XwaylandManager* xwayland = server_.xwayland();
	if (!xwayland) return nullptr;
	double nx = 0.0;
	double ny = 0.0;
	wlr_scene_node* node = wlr_scene_node_at(&server_.scene()->tree.node,
		lx, ly, &nx, &ny);
	XwaylandView* view = xwayland->titleBarOwner(node);
	if (view) part = view->titleBarPartAt(lx, ly);
	return part == XwaylandTitleBar::Part::None ? nullptr : view;
}

void Cursor::pressTouchTitleBar(std::int32_t seatTouchId, XwaylandView& view,
		XwaylandTitleBar::Part part) {
	touchTitleBarPresses_[seatTouchId] = TitleBarPress{&view, part};
}

bool Cursor::releaseTouchTitleBar(std::int32_t seatTouchId, double lx,
		double ly) {
	const auto iterator = touchTitleBarPresses_.find(seatTouchId);
	if (iterator == touchTitleBarPresses_.end()) return false;
	const TitleBarPress press = iterator->second;
	touchTitleBarPresses_.erase(iterator);
	XwaylandTitleBar::Part part = XwaylandTitleBar::Part::None;
	if (titleBarAt(lx, ly, part) == press.view && part == press.part) {
		press.view->pressTitleBarButton(part);
	}
	return true;
}

void Cursor::cancelTouchTitleBar(std::int32_t seatTouchId) noexcept {
	touchTitleBarPresses_.erase(seatTouchId);
}

void Cursor::forgetTitleBarView(const XwaylandView* view) noexcept {
	if (pressedTitleBarView_ == view) {
		pressedTitleBarView_ = nullptr;
		pressedTitleBarPart_ = XwaylandTitleBar::Part::None;
	}
	std::erase_if(touchTitleBarPresses_, [view](const auto& entry) {
		return entry.second.view == view;
	});
}

bool Cursor::sendPressToXwaylandMenu() {
	XwaylandManager* xwayland = server_.xwayland();
	if (!xwayland) return false;
	wlr_surface* hit = nullptr;
	double hx = 0.0;
	double hy = 0.0;
	viewAt(cursor_->x, cursor_->y, hit, hx, hy);
	if (XwaylandManager::isXwaylandSurface(hit)) return false;
	double sx = 0.0;
	double sy = 0.0;
	wlr_surface* menu = xwayland->outsidePressTarget(cursor_->x, cursor_->y,
		sx, sy);
	if (!menu) return false;
	// The press (and, through the X11 implicit grab in processMotion, its
	// release) goes to the menu at a point outside it: the X11 app sees a
	// click outside its menu and closes it, like on an X11 desktop. The
	// click is not passed on to what is under it.
	wlr_seat_pointer_notify_enter(server_.seat(), menu, sx, sy);
	return true;
}

void Cursor::processMotion(std::uint32_t timeMsec) {
	if (mode_ == CursorMode::Move) {
		if (restorePending_) {
			if (cursor_->y - grabStartY_ < restoreDragDistance) return;
			const auto normal = grabbedView_->normalGeometry();
			const int width = grabbedView_->geometry().width;
			const double horizontalAnchor = std::clamp(grabX_ / std::max(1, width), 0.0, 1.0);
			grabX_ = horizontalAnchor * normal.width;
			grabY_ = std::clamp(grabY_, 0.0, static_cast<double>(std::min(32, normal.height)));
			restorePending_ = false;
			grabbedView_->restoreForDrag(static_cast<int>(cursor_->x - grabX_),
				static_cast<int>(cursor_->y - grabY_));
		}
		grabbedView_->moveForDrag(
			static_cast<int>(cursor_->x - grabX_),
			static_cast<int>(cursor_->y - grabY_));
		updateMaximizePreview();
		return;
	}
	if (mode_ == CursorMode::Resize) {
		const double borderX = cursor_->x - grabX_;
		const double borderY = cursor_->y - grabY_;
		int left = grabGeometry_.x;
		int right = grabGeometry_.x + grabGeometry_.width;
		int top = grabGeometry_.y;
		int bottom = grabGeometry_.y + grabGeometry_.height;
		if ((resizeEdges_ & WLR_EDGE_TOP) != 0U) {
			top = static_cast<int>(borderY);
		} else if ((resizeEdges_ & WLR_EDGE_BOTTOM) != 0U) {
			bottom = static_cast<int>(borderY);
		}
		if ((resizeEdges_ & WLR_EDGE_LEFT) != 0U) {
			left = static_cast<int>(borderX);
		} else if ((resizeEdges_ & WLR_EDGE_RIGHT) != 0U) {
			right = static_cast<int>(borderX);
		}
		if (right <= left) {
			right = left + 1;
		}
		if (bottom <= top) {
			bottom = top + 1;
		}
		grabbedView_->setPosition(left, top);
		top = grabbedView_->sceneTree()->node.y;
		bottom = std::max(bottom, top + 1);
		grabbedView_->requestSize(right - left, bottom - top);
		return;
	}

	// While a button is held on an X11 window, keep sending motion to it
	// (an implicit grab): Xwayland does not turn wl_pointer.leave into a
	// ButtonRelease, so the X11 client would otherwise keep a drag (text
	// selection, scrollbar) going after the pointer left the window, for
	// example over the compositor-drawn title bar right above it.
	wlr_seat* seat = server_.seat();
	wlr_surface* held = seat->pointer_state.focused_surface;
	XwaylandManager* xwayland = server_.xwayland();
	double ox = 0.0;
	double oy = 0.0;
	if (held && seat->pointer_state.button_count > 0 && xwayland &&
			xwayland->isXwaylandSurface(held) &&
			sceneSurfaceOrigin(server_.scene()->tree.node, held, ox, oy)) {
		const double scale = server_.surfaceInputScale(held);
		wlr_seat_pointer_notify_motion(seat, timeMsec,
			(cursor_->x - ox) * scale, (cursor_->y - oy) * scale);
		return;
	}

	wlr_surface* surface = nullptr;
	double sx = 0.0;
	double sy = 0.0;
	viewAt(cursor_->x, cursor_->y, surface, sx, sy);
	if (!surface) {
		wlr_cursor_set_xcursor(cursor_, xcursorManager_, "default");
		wlr_seat_pointer_notify_clear_focus(server_.seat());
		return;
	}
	wlr_seat_pointer_notify_enter(server_.seat(), surface, sx, sy);
	wlr_seat_pointer_notify_motion(server_.seat(), timeMsec, sx, sy);
}

bool Cursor::beginInteractive(View& view, CursorMode mode,
		std::uint32_t edges, std::uint32_t serial) {
	if (view.fullscreenScheduled()) return false;
	if (view.maximizeScheduled() && mode != CursorMode::Move) {
		return false;
	}
	cancelInteractive();
	grabbedView_ = &view;
	mode_ = mode;
	lastRequestSerial_ = serial;
	const wlr_box geometry = view.geometry();
	if (mode == CursorMode::Move) {
		moveButton_ = lastPressedButton_;
		restorePending_ = view.maximizeScheduled();
		grabStartY_ = cursor_->y;
		grabX_ = cursor_->x - view.sceneTree()->node.x;
		grabY_ = cursor_->y - view.sceneTree()->node.y;
		return true;
	}
	const double borderX = view.sceneTree()->node.x +
		((edges & WLR_EDGE_RIGHT) != 0U ? geometry.width : 0);
	const double borderY = view.sceneTree()->node.y +
		((edges & WLR_EDGE_BOTTOM) != 0U ? geometry.height : 0);
	grabX_ = cursor_->x - borderX;
	grabY_ = cursor_->y - borderY;
	grabGeometry_ = geometry;
	grabGeometry_.x = view.sceneTree()->node.x;
	grabGeometry_.y = view.sceneTree()->node.y;
	resizeEdges_ = edges;
	return true;
}

bool Cursor::beginTouchInteractive(View& view, CursorMode mode,
		std::uint32_t edges, double lx, double ly, std::int32_t seatTouchId,
		std::uint32_t serial) {
	wlr_cursor_warp(cursor_, nullptr, lx, ly);
	if (beginInteractive(view, mode, edges, serial)) {
		touchDriver_ = seatTouchId;
		return true;
	}
	return false;
}

bool Cursor::isActiveGrabFor(const View* view, CursorMode mode,
		std::uint32_t edges, std::uint32_t serial) const noexcept {
	return serial != 0 && grabbedView_ == view && mode_ == mode &&
		serial == lastRequestSerial_ &&
		(mode != CursorMode::Resize || resizeEdges_ == edges);
}

void Cursor::driveTouchGrab(double lx, double ly, std::uint32_t timeMsec) {
	if (!touchDriver_) {
		return;
	}
	wlr_cursor_warp(cursor_, nullptr, lx, ly);
	processMotion(timeMsec);
}

void Cursor::finishTouchGrab() {
	if (!touchDriver_) {
		return;
	}
	finishInteractive();
}

void Cursor::cancelTouchGrab() {
	if (!touchDriver_) {
		return;
	}
	cancelInteractive();
}

void Cursor::cancelInteractive() noexcept {
	if (maximizePreview_) maximizePreview_->hide();
	maximizeGesture_.reset();
	moveButton_ = 0;
	restorePending_ = false;
	mode_ = CursorMode::Passthrough;
	grabbedView_ = nullptr;
	touchDriver_.reset();
	resizeEdges_ = 0;
}

void Cursor::updateMaximizePreview() {
	if (mode_ != CursorMode::Move || !grabbedView_) return;
	if (restorePending_ || grabbedView_->restoring()) {
		maximizeGesture_.reset();
		maximizePreview_->hide();
		return;
	}
	auto* output = wlr_output_layout_output_at(server_.outputLayout(), cursor_->x, cursor_->y);
	wlr_box target{};
	bool windowAtBoundary = false;
	bool pointerAtBoundary = false;
	if (output) {
		wlr_box full{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &full);
		target = server_.placementArea(output);
		const auto& node = grabbedView_->sceneTree()->node;
		const auto geometry = grabbedView_->geometry();
		const bool overlapsOutput = node.x < full.x + full.width &&
			node.x + geometry.width > full.x && node.y + geometry.height > full.y;
		// The trigger is the reserved TopBar. When the bar is elsewhere (e.g.
		// at the bottom), use a band of the same height at the top edge: a
		// single top pixel is practically unreachable by touch.
		const int triggerBottom = std::max(target.y, full.y + topEdgeTrigger);
		windowAtBoundary = overlapsOutput && node.y <= triggerBottom;
		pointerAtBoundary = cursor_->y <= triggerBottom;
	}
	maximizeGesture_.update(windowAtBoundary, pointerAtBoundary);
	if (maximizeGesture_.armed()) {
		wlr_box from = grabbedView_->geometry();
		from.x = grabbedView_->sceneTree()->node.x;
		from.y = grabbedView_->sceneTree()->node.y;
		maximizePreview_->show(from, target);
	} else {
		maximizePreview_->hide();
	}
}

void Cursor::refreshMaximizePreview() {
	// Recheck both positions when reservations or outputs change.
	updateMaximizePreview();
}

void Cursor::finishInteractive() {
	updateMaximizePreview();
	View* view = grabbedView_;
	auto* output = wlr_output_layout_output_at(server_.outputLayout(), cursor_->x, cursor_->y);
	const bool maximize = mode_ == CursorMode::Move && maximizeGesture_.armed() && output;
	cancelInteractive();
	if (maximize && view) view->maximize(output);
}

void Cursor::handleMotion(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_pointer_motion_event*>(data);
	wlr_cursor_move(cursor.cursor_, &event->pointer->base,
		event->delta_x, event->delta_y);
	cursor.processMotion(event->time_msec);
}

void Cursor::handleMotionAbsolute(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_pointer_motion_absolute_event*>(data);
	wlr_cursor_warp_absolute(cursor.cursor_, &event->pointer->base,
		event->x, event->y);
	cursor.processMotion(event->time_msec);
}

void Cursor::handleButton(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_pointer_button_event*>(data);
	// Win+click must not open the launcher on Win's release (Shortcuts D1).
	cursor.server_.shortcuts().cancelModifierOnly();
	const bool pressed = event->state == WL_POINTER_BUTTON_STATE_PRESSED;
	if (pressed) cursor.lastPressedButton_ = event->button;
	if (pressed && cursor.mode_ == CursorMode::Passthrough &&
			cursor.server_.seat()->pointer_state.button_count == 0 &&
			cursor.sendPressToXwaylandMenu()) {
		wlr_seat_pointer_notify_button(cursor.server_.seat(), event->time_msec,
			event->button, event->state);
		return;
	}
	XwaylandTitleBar::Part part = XwaylandTitleBar::Part::None;
	XwaylandView* titleBarView = cursor.mode_ == CursorMode::Passthrough
		? cursor.titleBarAt(cursor.cursor_->x, cursor.cursor_->y, part)
		: nullptr;
	// The compositor's own X11 title bar. No client sees these presses and
	// releases, even one that still holds pointer focus because the bar
	// appeared under a pointer that has not moved since.
	if (pressed && titleBarView && cursor.server_.seat()->pointer_state.button_count == 0) {
		titleBarView->focus(titleBarView->surface());
		if (part == XwaylandTitleBar::Part::Drag) {
			cursor.beginInteractive(*titleBarView, CursorMode::Move, 0, 0);
		} else if (event->button == BTN_LEFT) {
			cursor.pressedTitleBarView_ = titleBarView;
			cursor.pressedTitleBarPart_ = part;
		}
		return;
	}
	if (!pressed && cursor.pressedTitleBarView_ && event->button == BTN_LEFT) {
		const bool sameButton = titleBarView == cursor.pressedTitleBarView_ &&
			part == cursor.pressedTitleBarPart_;
		cursor.pressedTitleBarView_ = nullptr;
		cursor.pressedTitleBarPart_ = XwaylandTitleBar::Part::None;
		if (sameButton) titleBarView->pressTitleBarButton(part);
		return;
	}
	wlr_seat_pointer_notify_button(cursor.server_.seat(), event->time_msec,
		event->button, event->state);
	if (pressed) {
		wlr_surface* surface = nullptr;
		double sx = 0.0;
		double sy = 0.0;
		if (View* view = cursor.viewAt(cursor.cursor_->x, cursor.cursor_->y,
				surface, sx, sy)) {
			view->focus(view->surface());
		} else if (surface) {
			cursor.server_.focusSurface(surface);
		}
	} else if (cursor.mode_ != CursorMode::Passthrough &&
			(event->button == cursor.moveButton_ || cursor.server_.seat()->pointer_state.button_count == 0)) {
		cursor.finishInteractive();
	}
}

void Cursor::handleAxis(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_pointer_axis_event*>(data);
	cursor.server_.shortcuts().cancelModifierOnly();
	wlr_seat_pointer_notify_axis(cursor.server_.seat(), event->time_msec,
		event->orientation, event->delta, event->delta_discrete,
		event->source, event->relative_direction);
}

void Cursor::handleFrame(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& cursor = SignalListener::owner<Cursor>(listener);
	wlr_seat_pointer_notify_frame(cursor.server_.seat());
}

void Cursor::handleTouchFrame(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& cursor = SignalListener::owner<Cursor>(listener);
	wlr_seat_touch_notify_frame(cursor.server_.seat());
}

void Cursor::handleRequestSetCursor(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_seat_pointer_request_set_cursor_event*>(data);
	if (event->seat_client == cursor.server_.seat()->pointer_state.focused_client) {
		wlr_cursor_set_surface(cursor.cursor_, event->surface,
			event->hotspot_x, event->hotspot_y);
	}
}

void Cursor::handleRequestSetShape(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<
		wlr_cursor_shape_manager_v1_request_set_shape_event*>(data);
	if (event->device_type !=
		WLR_CURSOR_SHAPE_MANAGER_V1_DEVICE_TYPE_POINTER) {
		return;
	}
	if (event->seat_client !=
		cursor.server_.seat()->pointer_state.focused_client) {
		return;
	}
	// Thin themes may miss the modern name; walk documented aliases and
	// leave the cursor alone when nothing matches.
	for (const std::string& name :
		cursorShapeCandidates(wlr_cursor_shape_v1_name(event->shape))) {
		if (wlr_xcursor_manager_get_xcursor(
				cursor.xcursorManager_, name.c_str(), 1.0F)) {
			wlr_cursor_set_xcursor(
				cursor.cursor_, cursor.xcursorManager_, name.c_str());
			return;
		}
	}
}

} // namespace pane
