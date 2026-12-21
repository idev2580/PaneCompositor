// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
	// Whether the current gesture of each kind reached clients. A
	// gesture begun while the screens are off is dropped whole, and one
	// begun before keeps going so clients always see begin..end pairs.
	bool swipeActive_{};
	bool pinchActive_{};
	bool holdActive_{};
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
