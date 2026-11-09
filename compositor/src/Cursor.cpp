#include "pane/Cursor.hpp"

#include "pane/Server.hpp"
#include "pane/PointerGestures.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

Cursor::Cursor(Server& server) noexcept
	: server_{server},
	  motionListener_{this, &Cursor::handleMotion},
	  motionAbsoluteListener_{this, &Cursor::handleMotionAbsolute},
	  buttonListener_{this, &Cursor::handleButton},
	  axisListener_{this, &Cursor::handleAxis},
	  frameListener_{this, &Cursor::handleFrame},
	  requestSetCursorListener_{this, &Cursor::handleRequestSetCursor} {}

std::unique_ptr<Cursor> Cursor::create(Server& server) {
	auto cursor = std::unique_ptr<Cursor>{new Cursor{server}};
	return cursor->initialize() ? std::move(cursor) : nullptr;
}

bool Cursor::initialize() {
	cursor_ = wlr_cursor_create();
	xcursorManager_ = wlr_xcursor_manager_create(nullptr, 24);
	if (!cursor_ || !xcursorManager_) {
		return false;
	}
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
	requestSetCursorListener_.connect(server_.seat()->events.request_set_cursor);
	return true;
}

Cursor::~Cursor() {
	gestures_.reset();
	motionListener_.disconnect();
	motionAbsoluteListener_.disconnect();
	buttonListener_.disconnect();
	axisListener_.disconnect();
	frameListener_.disconnect();
	requestSetCursorListener_.disconnect();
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

void Cursor::processMotion(std::uint32_t timeMsec) {
	if (mode_ == CursorMode::Move) {
		wlr_scene_node_set_position(&grabbedView_->sceneTree()->node,
			static_cast<int>(cursor_->x - grabX_),
			static_cast<int>(cursor_->y - grabY_));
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
		const wlr_box geometry = grabbedView_->toplevel()->base->geometry;
		wlr_scene_node_set_position(&grabbedView_->sceneTree()->node,
			left - geometry.x, top - geometry.y);
		wlr_xdg_toplevel_set_size(grabbedView_->toplevel(), right - left,
			bottom - top);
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

void Cursor::beginInteractive(View& view, CursorMode mode,
		std::uint32_t edges) {
	if (view.toplevel()->scheduled.maximized || view.toplevel()->scheduled.fullscreen) return;
	grabbedView_ = &view;
	mode_ = mode;
	const wlr_box geometry = view.toplevel()->base->geometry;
	if (mode == CursorMode::Move) {
		grabX_ = cursor_->x - view.sceneTree()->node.x;
		grabY_ = cursor_->y - view.sceneTree()->node.y;
		return;
	}
	const double borderX = view.sceneTree()->node.x + geometry.x +
		((edges & WLR_EDGE_RIGHT) != 0U ? geometry.width : 0);
	const double borderY = view.sceneTree()->node.y + geometry.y +
		((edges & WLR_EDGE_BOTTOM) != 0U ? geometry.height : 0);
	grabX_ = cursor_->x - borderX;
	grabY_ = cursor_->y - borderY;
	grabGeometry_ = geometry;
	grabGeometry_.x += view.sceneTree()->node.x;
	grabGeometry_.y += view.sceneTree()->node.y;
	resizeEdges_ = edges;
}

void Cursor::cancelInteractive() noexcept {
	mode_ = CursorMode::Passthrough;
	grabbedView_ = nullptr;
	resizeEdges_ = 0;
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
	wlr_seat_pointer_notify_button(cursor.server_.seat(), event->time_msec,
		event->button, event->state);
	if (event->state == WL_POINTER_BUTTON_STATE_PRESSED) {
		wlr_surface* surface = nullptr;
		double sx = 0.0;
		double sy = 0.0;
		if (View* view = cursor.viewAt(cursor.cursor_->x, cursor.cursor_->y,
				surface, sx, sy)) {
			view->focus(surface);
		} else if (surface) {
			cursor.server_.focusSurface(surface);
		}
	} else if (cursor.mode_ != CursorMode::Passthrough &&
			cursor.server_.seat()->pointer_state.button_count == 0) {
		cursor.cancelInteractive();
	}
}

void Cursor::handleAxis(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_pointer_axis_event*>(data);
	wlr_seat_pointer_notify_axis(cursor.server_.seat(), event->time_msec,
		event->orientation, event->delta, event->delta_discrete,
		event->source, event->relative_direction);
}

void Cursor::handleFrame(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& cursor = SignalListener::owner<Cursor>(listener);
	wlr_seat_pointer_notify_frame(cursor.server_.seat());
}

void Cursor::handleRequestSetCursor(wl_listener* listener, void* data) {
	auto& cursor = SignalListener::owner<Cursor>(listener);
	auto* event = static_cast<wlr_seat_pointer_request_set_cursor_event*>(data);
	if (event->seat_client == cursor.server_.seat()->pointer_state.focused_client) {
		wlr_cursor_set_surface(cursor.cursor_, event->surface,
			event->hotspot_x, event->hotspot_y);
	}
}

} // namespace pane
