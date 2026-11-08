#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_cursor;
struct wlr_pointer_gestures_v1;

namespace pane {

class Server;

class PointerGestures final {
public:
	static std::unique_ptr<PointerGestures> create(Server& server, wlr_cursor& cursor);
	PointerGestures(const PointerGestures&) = delete;
	PointerGestures& operator=(const PointerGestures&) = delete;

private:
	PointerGestures(Server& server) noexcept;
	static void handleSwipeBegin(wl_listener* listener, void* data);
	static void handleSwipeUpdate(wl_listener* listener, void* data);
	static void handleSwipeEnd(wl_listener* listener, void* data);
	static void handlePinchBegin(wl_listener* listener, void* data);
	static void handlePinchUpdate(wl_listener* listener, void* data);
	static void handlePinchEnd(wl_listener* listener, void* data);
	static void handleHoldBegin(wl_listener* listener, void* data);
	static void handleHoldEnd(wl_listener* listener, void* data);

	Server& server_;
	wlr_pointer_gestures_v1* gestures_{};
	SignalListener swipeBeginListener_;
	SignalListener swipeUpdateListener_;
	SignalListener swipeEndListener_;
	SignalListener pinchBeginListener_;
	SignalListener pinchUpdateListener_;
	SignalListener pinchEndListener_;
	SignalListener holdBeginListener_;
	SignalListener holdEndListener_;
};

} // namespace pane
