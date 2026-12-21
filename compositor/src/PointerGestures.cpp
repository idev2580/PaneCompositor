// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PointerGestures.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

PointerGestures::PointerGestures(Server& server) noexcept
	: server_{server},
	  swipeBeginListener_{this, &PointerGestures::handleSwipeBegin},
	  swipeUpdateListener_{this, &PointerGestures::handleSwipeUpdate},
	  swipeEndListener_{this, &PointerGestures::handleSwipeEnd},
	  pinchBeginListener_{this, &PointerGestures::handlePinchBegin},
	  pinchUpdateListener_{this, &PointerGestures::handlePinchUpdate},
	  pinchEndListener_{this, &PointerGestures::handlePinchEnd},
	  holdBeginListener_{this, &PointerGestures::handleHoldBegin},
	  holdEndListener_{this, &PointerGestures::handleHoldEnd} {}

std::unique_ptr<PointerGestures> PointerGestures::create(Server& server,
		wlr_cursor& cursor) {
	auto gestures = std::unique_ptr<PointerGestures>{new PointerGestures{server}};
	gestures->gestures_ = wlr_pointer_gestures_v1_create(server.display());
	if (!gestures->gestures_) {
		return nullptr;
	}
	gestures->swipeBeginListener_.connect(cursor.events.swipe_begin);
	gestures->swipeUpdateListener_.connect(cursor.events.swipe_update);
	gestures->swipeEndListener_.connect(cursor.events.swipe_end);
	gestures->pinchBeginListener_.connect(cursor.events.pinch_begin);
	gestures->pinchUpdateListener_.connect(cursor.events.pinch_update);
	gestures->pinchEndListener_.connect(cursor.events.pinch_end);
	gestures->holdBeginListener_.connect(cursor.events.hold_begin);
	gestures->holdEndListener_.connect(cursor.events.hold_end);
	return gestures;
}

void PointerGestures::handleSwipeBegin(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	// Screens are off: the gesture only wakes them and is dropped whole.
	gestures.swipeActive_ = !gestures.server_.powerManager().wakeOnInput();
	gestures.server_.powerManager().noteActivity();
	if (!gestures.swipeActive_) {
		return;
	}
	const auto& event = *static_cast<wlr_pointer_swipe_begin_event*>(data);
	wlr_pointer_gestures_v1_send_swipe_begin(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.fingers);
}

void PointerGestures::handleSwipeUpdate(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	gestures.server_.powerManager().noteActivity();
	if (!gestures.swipeActive_) {
		return;
	}
	const auto& event = *static_cast<wlr_pointer_swipe_update_event*>(data);
	wlr_pointer_gestures_v1_send_swipe_update(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.dx, event.dy);
}

void PointerGestures::handleSwipeEnd(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	gestures.server_.powerManager().noteActivity();
	if (!gestures.swipeActive_) {
		return;
	}
	gestures.swipeActive_ = false;
	const auto& event = *static_cast<wlr_pointer_swipe_end_event*>(data);
	wlr_pointer_gestures_v1_send_swipe_end(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.cancelled);
}

void PointerGestures::handlePinchBegin(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	// Screens are off: the gesture only wakes them and is dropped whole.
	gestures.pinchActive_ = !gestures.server_.powerManager().wakeOnInput();
	gestures.server_.powerManager().noteActivity();
	if (!gestures.pinchActive_) {
		return;
	}
	const auto& event = *static_cast<wlr_pointer_pinch_begin_event*>(data);
	wlr_pointer_gestures_v1_send_pinch_begin(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.fingers);
}

void PointerGestures::handlePinchUpdate(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	gestures.server_.powerManager().noteActivity();
	if (!gestures.pinchActive_) {
		return;
	}
	const auto& event = *static_cast<wlr_pointer_pinch_update_event*>(data);
	wlr_pointer_gestures_v1_send_pinch_update(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.dx, event.dy, event.scale, event.rotation);
}

void PointerGestures::handlePinchEnd(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	gestures.server_.powerManager().noteActivity();
	if (!gestures.pinchActive_) {
		return;
	}
	gestures.pinchActive_ = false;
	const auto& event = *static_cast<wlr_pointer_pinch_end_event*>(data);
	wlr_pointer_gestures_v1_send_pinch_end(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.cancelled);
}

void PointerGestures::handleHoldBegin(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	// Screens are off: the gesture only wakes them and is dropped whole.
	gestures.holdActive_ = !gestures.server_.powerManager().wakeOnInput();
	gestures.server_.powerManager().noteActivity();
	if (!gestures.holdActive_) {
		return;
	}
	const auto& event = *static_cast<wlr_pointer_hold_begin_event*>(data);
	wlr_pointer_gestures_v1_send_hold_begin(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.fingers);
}

void PointerGestures::handleHoldEnd(wl_listener* listener, void* data) {
	auto& gestures = SignalListener::owner<PointerGestures>(listener);
	gestures.server_.powerManager().noteActivity();
	if (!gestures.holdActive_) {
		return;
	}
	gestures.holdActive_ = false;
	const auto& event = *static_cast<wlr_pointer_hold_end_event*>(data);
	wlr_pointer_gestures_v1_send_hold_end(gestures.gestures_,
		gestures.server_.seat(), event.time_msec, event.cancelled);
}

} // namespace pane
