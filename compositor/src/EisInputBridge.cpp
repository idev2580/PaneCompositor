// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/EisInputBridge.hpp"

#include "pane/Cursor.hpp"
#include "pane/Keyboard.hpp"
#include "pane/Output.hpp"
#include "pane/PowerManager.hpp"
#include "pane/SceneSurfaceOrigin.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <cmath>
#include <ctime>

extern "C" {
#include <wlr/interfaces/wlr_keyboard.h>
}

namespace pane {
namespace {

const wlr_keyboard_impl eisKeyboardImpl{
	.name = "pane-eis-keyboard",
	.led_update = nullptr,
};

} // namespace

EisInputBridge::EisInputBridge(Server& server) : server_{server} {}

EisInputBridge::~EisInputBridge() {
	keyboardHandler_.reset();
	if (keyboardInitialized_) {
		wlr_keyboard_finish(&keyboard_);
		keyboardInitialized_ = false;
	}
}

bool EisInputBridge::initialize() {
	wlr_keyboard_init(&keyboard_, &eisKeyboardImpl, "pane-eis-keyboard");
	keyboardInitialized_ = true;
	xkb_keymap* map = server_.buildKeyboardKeymap();
	if (!map) {
		return false;
	}
	const bool ok = wlr_keyboard_set_keymap(&keyboard_, map);
	xkb_keymap_unref(map);
	if (!ok) {
		return false;
	}
	wlr_keyboard_set_repeat_info(&keyboard_, 25, 600);
	keyboardHandler_ = Keyboard::attachRemote(server_, keyboard_);
	return true;
}

xkb_keymap* EisInputBridge::keymap() const noexcept {
	return keyboardInitialized_ ? keyboard_.keymap : nullptr;
}

void EisInputBridge::currentModifiers(std::uint32_t& depressed,
	std::uint32_t& latched, std::uint32_t& locked,
	std::uint32_t& group) const noexcept {
	if (!keyboardInitialized_) {
		depressed = latched = locked = group = 0;
		return;
	}
	depressed = keyboard_.modifiers.depressed;
	latched = keyboard_.modifiers.latched;
	locked = keyboard_.modifiers.locked;
	group = keyboard_.modifiers.group;
}

std::uint32_t EisInputBridge::nowMsec() noexcept {
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<std::uint32_t>(
		now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

bool EisInputBridge::outputCoordsToLayout(std::string_view outputName,
	double x, double y, double& lx, double& ly) const noexcept {
	wlr_output* output = nullptr;
	if (!outputName.empty()) {
		if (const Output* found = server_.findOutput(outputName)) {
			output = found->wlrOutput();
		} else {
			// Window streams use the ext-foreign-toplevel identifier.
			// Resolve it on every event so moving the window keeps input aligned.
			for (const View* view : server_.stackedViews()) {
				if (view && view->mapped() && view->toplevelIdentifier() == outputName) {
					const wlr_box box = view->logicalBounds();
					return remote_input::resolveOutputPoint(
						x, y, box.x, box.y, box.width, box.height, lx, ly);
				}
			}
			return false;
		}
	}
	if (!output) {
		output = wlr_output_layout_get_center_output(server_.outputLayout());
	}
	if (!output) {
		lx = x;
		ly = y;
		return true;
	}
	wlr_box box{};
	wlr_output_layout_get_box(server_.outputLayout(), output, &box);
	return remote_input::resolveOutputPoint(
		x, y, box.x, box.y, box.width, box.height, lx, ly);
}

void EisInputBridge::pointerMotion(
	double dx, double dy, std::uint32_t timeMsec) {
	server_.cursor().injectMotion(dx, dy, timeMsec);
}

void EisInputBridge::pointerMotionAbsolute(
	double lx, double ly, std::uint32_t timeMsec) {
	server_.cursor().injectMotionAbsolute(lx, ly, timeMsec);
}

void EisInputBridge::pointerMotionAbsoluteOnOutput(std::string_view outputName,
	double x, double y, std::uint32_t timeMsec) {
	double lx = 0.0;
	double ly = 0.0;
	if (outputCoordsToLayout(outputName, x, y, lx, ly)) {
		server_.cursor().injectMotionAbsolute(lx, ly, timeMsec);
	}
}

void EisInputBridge::pointerButton(
	std::uint32_t button, bool pressed, std::uint32_t timeMsec) {
	server_.cursor().injectButton(button, pressed, timeMsec);
}

void EisInputBridge::pointerAxis(double dx, double dy, std::int32_t discreteX,
	std::int32_t discreteY, std::uint32_t timeMsec) {
	if (std::abs(dy) > 0.0 || discreteY != 0) {
		server_.cursor().injectAxis(false, dy, discreteY, timeMsec);
	}
	if (std::abs(dx) > 0.0 || discreteX != 0) {
		server_.cursor().injectAxis(true, dx, discreteX, timeMsec);
	}
}

void EisInputBridge::pointerFrame() {
	server_.cursor().injectFrame();
}

void EisInputBridge::keyboardKey(
	std::uint32_t keycode, bool pressed, std::uint32_t timeMsec) {
	if (!keyboardInitialized_ || server_.sessionLocked()) {
		return;
	}
	if (keycode > KEY_MAX) {
		return;
	}
	if (!loggedKeyboardInput_) {
		wlr_log(WLR_INFO, "First remote keyboard event received");
		loggedKeyboardInput_ = true;
	}
	wlr_keyboard_key_event event{};
	event.time_msec = timeMsec;
	event.keycode = keycode;
	event.update_state = true;
	event.state =
		pressed ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED;
	// Keyboard handles shortcuts, input method grabs and seat delivery once.
	wlr_keyboard_notify_key(&keyboard_, &event);
}

void EisInputBridge::keyboardKeysym(
	std::uint32_t keysym, bool pressed, std::uint32_t timeMsec) {
	if (!keyboardInitialized_ || !keyboard_.keymap || server_.sessionLocked()) {
		return;
	}
	const xkb_keycode_t minCode = xkb_keymap_min_keycode(keyboard_.keymap);
	const xkb_keycode_t maxCode = xkb_keymap_max_keycode(keyboard_.keymap);
	for (xkb_keycode_t code = minCode; code <= maxCode; ++code) {
		const xkb_level_index_t levels =
			xkb_keymap_num_levels_for_key(keyboard_.keymap, code, 0);
		for (xkb_level_index_t level = 0; level < levels && level < 2;
			 ++level) {
			const xkb_keysym_t* syms = nullptr;
			const int count = xkb_keymap_key_get_syms_by_level(
				keyboard_.keymap, code, 0, level, &syms);
			for (int i = 0; i < count; ++i) {
				if (syms[i] == keysym && code >= 8) {
					const std::uint32_t evdev = code - 8;
					if (level == 1 && pressed) {
						keyboardKey(KEY_LEFTSHIFT, true, timeMsec);
					}
					keyboardKey(evdev, pressed, timeMsec);
					if (level == 1 && !pressed) {
						keyboardKey(KEY_LEFTSHIFT, false, timeMsec);
					}
					return;
				}
			}
		}
	}
}

void EisInputBridge::touchDown(std::uint32_t clientTouchId, double lx,
	double ly, std::uint32_t timeMsec) {
	if (server_.sessionLocked() || server_.powerManager().wakeOnInput()) {
		return;
	}
	if (touchPoints_.contains(clientTouchId)) {
		return;
	}
	wlr_surface* surface = nullptr;
	double sx = 0.0;
	double sy = 0.0;
	View* view = server_.cursor().viewAt(lx, ly, surface, sx, sy);
	if (!surface) {
		return;
	}
	const std::int32_t seatId = server_.allocateTouchId();
	wlr_seat_touch_notify_down(server_.seat(), surface, timeMsec, seatId, sx,
		sy);
	touchPoints_.emplace(clientTouchId, seatId);
	if (view) {
		view->focus(view->surface());
	} else {
		server_.focusSurface(surface);
	}
}

void EisInputBridge::touchDownOnOutput(std::string_view outputName,
	std::uint32_t clientTouchId, double x, double y, std::uint32_t timeMsec) {
	double lx = 0.0;
	double ly = 0.0;
	if (outputCoordsToLayout(outputName, x, y, lx, ly)) {
		touchDown(clientTouchId, lx, ly, timeMsec);
	}
}

void EisInputBridge::touchMotion(std::uint32_t clientTouchId, double lx,
	double ly, std::uint32_t timeMsec) {
	if (server_.sessionLocked()) {
		return;
	}
	const auto it = touchPoints_.find(clientTouchId);
	if (it == touchPoints_.end()) {
		return;
	}
	auto* point = wlr_seat_touch_get_point(server_.seat(), it->second);
	if (!point || !point->surface) {
		return;
	}
	double ox = 0.0;
	double oy = 0.0;
	if (!sceneSurfaceOrigin(
			server_.scene()->tree.node, point->surface, ox, oy)) {
		return;
	}
	const double scale = server_.surfaceInputScale(point->surface);
	wlr_seat_touch_notify_motion(server_.seat(), timeMsec, it->second,
		(lx - ox) * scale, (ly - oy) * scale);
}

void EisInputBridge::touchMotionOnOutput(std::string_view outputName,
	std::uint32_t clientTouchId, double x, double y, std::uint32_t timeMsec) {
	double lx = 0.0;
	double ly = 0.0;
	if (outputCoordsToLayout(outputName, x, y, lx, ly)) {
		touchMotion(clientTouchId, lx, ly, timeMsec);
	}
}

void EisInputBridge::touchUp(
	std::uint32_t clientTouchId, bool cancel, std::uint32_t timeMsec) {
	const auto it = touchPoints_.find(clientTouchId);
	if (it == touchPoints_.end()) {
		return;
	}
	const std::int32_t seatId = it->second;
	touchPoints_.erase(it);
	auto* point = wlr_seat_touch_get_point(server_.seat(), seatId);
	if (!point) {
		return;
	}
	if (cancel) {
		wlr_seat_touch_notify_cancel(server_.seat(), point->client);
	} else {
		wlr_seat_touch_notify_up(server_.seat(), timeMsec, seatId);
	}
}

void EisInputBridge::touchFrame() {
	if (server_.sessionLocked()) {
		return;
	}
	wlr_seat_touch_notify_frame(server_.seat());
}

} // namespace pane
