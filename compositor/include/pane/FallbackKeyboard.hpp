// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/Wlroots.hpp"

namespace pane {

// Supplies a keymap between devices without counting as a physical keyboard.
class FallbackKeyboard final {
public:
	FallbackKeyboard();
	~FallbackKeyboard();
	FallbackKeyboard(const FallbackKeyboard&) = delete;
	FallbackKeyboard& operator=(const FallbackKeyboard&) = delete;

	bool setKeymap(xkb_keymap* map);
	wlr_keyboard* device() noexcept { return &keyboard_; }

private:
	wlr_keyboard keyboard_{};
};

} // namespace pane
