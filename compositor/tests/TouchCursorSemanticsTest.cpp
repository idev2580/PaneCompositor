// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// Guards the wlroots contract Touch.cpp relies on: cursor-level touch
// signals carry the originating device and output-transform-adjusted
// coordinates, and absolute_to_layout_coords() scales those into the
// mapped output box. A synthetic device feeds one touch_down through a
// headless output; no physical touchscreen is needed.
#include "pane/Wlroots.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace {

void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

bool near(double value, double expected) {
	return std::fabs(value - expected) < 1e-9;
}

double seenX = -1.0;
double seenY = -1.0;
const void* seenTouch = nullptr;
int seenCount = 0;

void onCursorDown(wl_listener* listener, void* data) {
	static_cast<void>(listener);
	const auto& event = *static_cast<wlr_touch_down_event*>(data);
	seenX = event.x;
	seenY = event.y;
	seenTouch = event.touch;
	++seenCount;
}

void emitDown(wlr_touch& touch, double x, double y) {
	seenX = -1.0;
	seenY = -1.0;
	seenTouch = nullptr;
	seenCount = 0;
	wlr_touch_down_event event{};
	event.touch = &touch;
	event.time_msec = 1000;
	event.touch_id = 7;
	event.x = x;
	event.y = y;
	wl_signal_emit_mutable(&touch.events.down, &event);
}

double seenMX = -1.0;
double seenMY = -1.0;
const void* seenMTouch = nullptr;
int seenMCount = 0;

void onCursorMotion(wl_listener* listener, void* data) {
	static_cast<void>(listener);
	const auto& event = *static_cast<wlr_touch_motion_event*>(data);
	seenMX = event.x;
	seenMY = event.y;
	seenMTouch = event.touch;
	++seenMCount;
}

const void* seenUTouch = nullptr;
std::int32_t seenUTouchId = -1;
int seenUCount = 0;

void onCursorUp(wl_listener* listener, void* data) {
	static_cast<void>(listener);
	const auto& event = *static_cast<wlr_touch_up_event*>(data);
	seenUTouch = event.touch;
	seenUTouchId = event.touch_id;
	++seenUCount;
}

int seenFCount = 0;

void onCursorFrame(wl_listener* listener, void* data) {
	static_cast<void>(listener);
	static_cast<void>(data);
	++seenFCount;
}

} // namespace

int main() {
	wl_display* display = wl_display_create();
	require(display, "A display is needed for the layout");
	wl_event_loop* loop = wl_display_get_event_loop(display);
	wlr_backend* backend = wlr_headless_backend_create(loop);
	require(backend, "A headless backend is needed for the output");
	wlr_output* output = wlr_headless_add_output(backend, 1920, 1080);
	require(output, "A headless output is needed for the mapping box");
	wlr_renderer* renderer = wlr_renderer_autocreate(backend);
	wlr_allocator* allocator = wlr_allocator_autocreate(backend, renderer);
	require(renderer && allocator, "A software renderer is available");
	require(wlr_output_init_render(output, allocator, renderer),
		"The headless output initializes rendering");
	wlr_output_layout* layout = wlr_output_layout_create(display);
	wlr_output_layout_add_auto(layout, output);
	wlr_cursor* cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(cursor, layout);

	wlr_touch touch{};
	touch.base.type = WLR_INPUT_DEVICE_TOUCH;
	wl_signal_init(&touch.base.events.destroy);
	wl_signal_init(&touch.events.down);
	wl_signal_init(&touch.events.up);
	wl_signal_init(&touch.events.motion);
	wl_signal_init(&touch.events.cancel);
	wl_signal_init(&touch.events.frame);
	wl_listener cursorDown{};
	cursorDown.notify = &onCursorDown;
	wl_signal_add(&cursor->events.touch_down, &cursorDown);
	wl_listener cursorMotion{};
	cursorMotion.notify = &onCursorMotion;
	wl_signal_add(&cursor->events.touch_motion, &cursorMotion);
	wl_listener cursorUp{};
	cursorUp.notify = &onCursorUp;
	wl_signal_add(&cursor->events.touch_up, &cursorUp);
	wl_listener cursorFrame{};
	cursorFrame.notify = &onCursorFrame;
	wl_signal_add(&cursor->events.touch_frame, &cursorFrame);
	wlr_cursor_attach_input_device(cursor, &touch.base);

	// Unmapped input spans the layout untouched.
	wlr_cursor_map_input_to_output(cursor, &touch.base, nullptr);
	output->transform = WL_OUTPUT_TRANSFORM_NORMAL;
	emitDown(touch, 0.25, 0.5);
	require(seenCount == 1, "One device down must reach cursor down once");
	require(seenTouch == wlr_touch_from_input_device(&touch.base),
		"The forwarded event must keep the originating touch device");
	require(near(seenX, 0.25) && near(seenY, 0.5),
		"Unmapped coordinates must pass through unchanged");

	// Mapped without rotation: identical to spanning a single output.
	wlr_cursor_map_input_to_output(cursor, &touch.base, output);
	emitDown(touch, 0.25, 0.5);
	require(seenCount == 1, "Mapped down must reach cursor down once");
	require(near(seenX, 0.25) && near(seenY, 0.5),
		"Coordinates must pass through unchanged at no rotation");
	double lx = -1.0, ly = -1.0;
	wlr_cursor_absolute_to_layout_coords(
		cursor, &touch.base, seenX, seenY, &lx, &ly);
	require(near(lx, 480.0) && near(ly, 540.0),
		"Layout coordinates must scale into the output box");

	// Mapped with rotation: wlroots pre-rotates, layout scales the rest.
	output->transform = WL_OUTPUT_TRANSFORM_90;
	emitDown(touch, 0.25, 0.5);
	require(seenCount == 1, "Rotated down must reach cursor down once");
	require(near(seenX, 0.5) && near(seenY, 0.25),
		"Mapped coordinates must arrive pre-rotated by the output");
	wlr_cursor_absolute_to_layout_coords(
		cursor, &touch.base, seenX, seenY, &lx, &ly);
	require(near(lx, 540.0) && near(ly, 480.0),
		"Rotated layout coordinates must land inside the output box");

	// The rest of the sequence follows the same contract: motion is
	// pre-rotated like down, up keeps the device and ID, and every
	// device frame produces exactly one cursor frame.
	wlr_touch_motion_event motion{};
	motion.touch = &touch;
	motion.time_msec = 1001;
	motion.touch_id = 7;
	motion.x = 0.25;
	motion.y = 0.5;
	wl_signal_emit_mutable(&touch.events.motion, &motion);
	require(seenMCount == 1, "One device motion must reach cursor motion once");
	require(seenMTouch == wlr_touch_from_input_device(&touch.base),
		"The forwarded motion must keep the originating touch device");
	require(near(seenMX, 0.5) && near(seenMY, 0.25),
		"Mapped motion must arrive pre-rotated by the output");

	wlr_touch_up_event up{};
	up.touch = &touch;
	up.time_msec = 1002;
	up.touch_id = 7;
	wl_signal_emit_mutable(&touch.events.up, &up);
	require(seenUCount == 1, "One device up must reach cursor up once");
	require(seenUTouch == wlr_touch_from_input_device(&touch.base),
		"The forwarded up must keep the originating touch device");
	require(seenUTouchId == 7, "The forwarded up must keep the touch ID");

	wl_signal_emit_mutable(&touch.events.frame, nullptr);
	require(seenFCount == 1, "One device frame must reach cursor frame once");

	std::cout << "Touch cursor semantics checks passed\n";
	return EXIT_SUCCESS;
}
