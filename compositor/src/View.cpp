#include "pane/View.hpp"

#include "pane/Cursor.hpp"
#include "pane/ForeignToplevel.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {

View::View(Server& server, wlr_xdg_toplevel* toplevel) noexcept
	: server_{server}, toplevel_{toplevel},
	  mapListener_{this, &View::handleMap},
	  unmapListener_{this, &View::handleUnmap},
	  commitListener_{this, &View::handleCommit},
	  destroyListener_{this, &View::handleDestroy},
	  requestMoveListener_{this, &View::handleRequestMove},
	  requestResizeListener_{this, &View::handleRequestResize},
	  requestMaximizeListener_{this, &View::handleRequestMaximize},
	  requestFullscreenListener_{this, &View::handleRequestFullscreen},
	  requestMinimizeListener_{this, &View::handleRequestMinimize} {}

std::unique_ptr<View> View::create(Server& server,
		wlr_xdg_toplevel* toplevel) {
	auto view = std::unique_ptr<View>{new View{server, toplevel}};
	return view->initialize() ? std::move(view) : nullptr;
}

bool View::initialize() {
	sceneTree_ = wlr_scene_xdg_surface_create(server_.viewTree(),
		toplevel_->base);
	if (!sceneTree_) {
		return false;
	}
	sceneTree_->node.data = this;
	wlr_scene_node_set_enabled(&sceneTree_->node, false);

	mapListener_.connect(toplevel_->base->surface->events.map);
	unmapListener_.connect(toplevel_->base->surface->events.unmap);
	commitListener_.connect(toplevel_->base->surface->events.commit);
	destroyListener_.connect(toplevel_->events.destroy);
	requestMoveListener_.connect(toplevel_->events.request_move);
	requestResizeListener_.connect(toplevel_->events.request_resize);
	requestMaximizeListener_.connect(toplevel_->events.request_maximize);
	requestFullscreenListener_.connect(toplevel_->events.request_fullscreen);
	requestMinimizeListener_.connect(toplevel_->events.request_minimize);
	return true;
}

View::~View() {
	foreign_.reset();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	commitListener_.disconnect();
	destroyListener_.disconnect();
	requestMoveListener_.disconnect();
	requestResizeListener_.disconnect();
	requestMaximizeListener_.disconnect();
	requestFullscreenListener_.disconnect();
	requestMinimizeListener_.disconnect();
	if (sceneTree_) {
		wlr_scene_node_destroy(&sceneTree_->node);
		sceneTree_ = nullptr;
	}
}

void View::focus(wlr_surface* surface) {
	if (!mapped_) {
		return;
	}
	wlr_surface* previous = server_.seat()->keyboard_state.focused_surface;
	if (previous == surface) {
		wlr_scene_node_raise_to_top(&sceneTree_->node);
		return;
	}
	if (View* previousView = server_.viewForSurface(previous)) {
		previousView->setActive(false);
	}
	wlr_scene_node_raise_to_top(&sceneTree_->node);
	setActive(true);

	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(server_.seat())) {
		wlr_seat_keyboard_notify_enter(server_.seat(), surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	} else {
		wlr_keyboard_modifiers modifiers{};
		wlr_seat_keyboard_notify_enter(server_.seat(), surface, nullptr, 0,
			&modifiers);
	}
}

void View::setActive(bool active) {
	wlr_xdg_toplevel_set_activated(toplevel_, active);
	if (foreign_) foreign_->setActive(active);
}

void View::close() {
	if (toplevel_) {
		wlr_xdg_toplevel_send_close(toplevel_);
	}
}

void View::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	const wlr_box area = view.server_.placementArea();
	const wlr_box geometry = view.toplevel_->base->geometry;
	if (area.width > 0 && area.height > 0) {
		wlr_scene_node_set_position(&view.sceneTree_->node,
			area.x + std::max(0, (area.width - geometry.width) / 2) - geometry.x,
			area.y + std::max(0, (area.height - geometry.height) / 2) - geometry.y);
	}
	view.mapped_ = true;
	view.foreign_ = ForeignToplevel::create(view.server_, view, view.server_.foreignToplevelManager());
	wlr_scene_node_set_enabled(&view.sceneTree_->node, true);
	view.focus(view.toplevel_->base->surface);
}

void View::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	view.foreign_.reset();
	view.mapped_ = false;
	wlr_scene_node_set_enabled(&view.sceneTree_->node, false);
	if (view.server_.cursor().grabbedView() == &view) {
		view.server_.cursor().cancelInteractive();
	}
	if (view.server_.seat()->keyboard_state.focused_surface ==
			view.toplevel_->base->surface) {
		view.server_.focusNext(&view);
	}
}

void View::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	if (view.foreign_) view.foreign_->update();
	if (!view.toplevel_->base->initial_commit) {
		return;
	}
	wlr_xdg_toplevel_set_wm_capabilities(view.toplevel_,
		WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE |
		WLR_XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN);
	wlr_xdg_toplevel_set_size(view.toplevel_, 0, 0);
}

void View::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	Server& server = view.server_;
	if (server.cursor().grabbedView() == &view) {
		server.cursor().cancelInteractive();
	}
	// wlr_scene_xdg_surface owns and destroys its tree with the XDG surface.
	view.foreign_.reset();
	view.sceneTree_ = nullptr;
	view.toplevel_ = nullptr;
	server.removeView(view);
}

void View::handleRequestMove(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<View>(listener);
	auto* event = static_cast<wlr_xdg_toplevel_move_event*>(data);
	if (event->seat == view.server_.seat()->pointer_state.focused_client) {
		view.server_.cursor().beginInteractive(view, CursorMode::Move, 0);
	}
}

void View::handleRequestResize(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<View>(listener);
	auto* event = static_cast<wlr_xdg_toplevel_resize_event*>(data);
	if (event->seat == view.server_.seat()->pointer_state.focused_client) {
		view.server_.cursor().beginInteractive(view, CursorMode::Resize,
			event->edges);
	}
}

void View::handleRequestMaximize(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	wlr_xdg_toplevel_set_maximized(view.toplevel_,
		view.toplevel_->requested.maximized);
}

void View::handleRequestFullscreen(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	wlr_xdg_toplevel_set_fullscreen(view.toplevel_,
		view.toplevel_->requested.fullscreen);
}

void View::handleRequestMinimize(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	// Minimize isn't advertised yet; acknowledge policy with an unchanged state.
	wlr_xdg_toplevel_set_suspended(view.toplevel_, false);
}

} // namespace pane
