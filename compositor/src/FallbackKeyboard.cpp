// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/FallbackKeyboard.hpp"

extern "C" {
#include <wlr/interfaces/wlr_keyboard.h>
}

namespace pane {
namespace {
const wlr_keyboard_impl implementation{
	.name = "pane-fallback-keyboard",
	.led_update = nullptr,
};
}

FallbackKeyboard::FallbackKeyboard() {
	wlr_keyboard_init(&keyboard_, &implementation, implementation.name);
	wlr_keyboard_set_repeat_info(&keyboard_, 25, 600);
}

FallbackKeyboard::~FallbackKeyboard() {
	wlr_keyboard_finish(&keyboard_);
}

bool FallbackKeyboard::setKeymap(xkb_keymap* map) {
	return wlr_keyboard_set_keymap(&keyboard_, map);
}

} // namespace pane
