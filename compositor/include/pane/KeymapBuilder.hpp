// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <map>
#include <string>
#include <string_view>

struct xkb_keymap;

namespace pane {

// Validates and compiles an XKB keymap with optional key remappings
// (e.g. "RALT" -> "Hangul", "CAPS" -> "Escape", "CAPS" -> "Control_L").
class KeymapBuilder final {
public:
	using RemapMap = std::map<std::string, std::string>;

	// Validates a physical XKB keycode name (e.g. "RALT", "CAPS", "LCTL").
	[[nodiscard]] static bool isValidSourceKey(std::string_view key) noexcept;
	// Validates a target XKB keysym name (e.g. "Hangul", "Escape", "NoSymbol").
	[[nodiscard]] static bool isValidTargetKeysym(std::string_view keysym);
	// Validates every entry in `remaps`.
	[[nodiscard]] static bool isValidRemaps(const RemapMap& remaps);

	// Builds an xkb_keymap incorporating `remaps`. Returns nullptr on error
	// (invalid names or XKB compilation failure). Caller owns the returned
	// keymap and must release it with xkb_keymap_unref().
	[[nodiscard]] static xkb_keymap* build(const RemapMap& remaps);
};

} // namespace pane
