// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace pane {

// Modifier bits of a shortcut. The values equal wlroots' WLR_MODIFIER_*
// bits (checked in Keyboard.cpp), so a wlr_keyboard modifier mask can be
// used directly after masking with shortcutModifierMask.
namespace ShortcutModifier {
inline constexpr std::uint32_t shift = 1U << 0;
inline constexpr std::uint32_t ctrl = 1U << 2;
inline constexpr std::uint32_t alt = 1U << 3;
inline constexpr std::uint32_t super = 1U << 6;
} // namespace ShortcutModifier

inline constexpr std::uint32_t shortcutModifierMask = ShortcutModifier::shift |
	ShortcutModifier::ctrl | ShortcutModifier::alt | ShortcutModifier::super;

// One key combination of a shortcut: a set of modifiers and one keysym.
// keysym 0 (XKB_KEY_NoSymbol) is a modifier-only combination such as
// "Super", which fires when the modifiers are released without any other
// key pressed in between (docs/design/Shortcuts.md D1).
//
// Text form (stored settings and D-Bus): "Ctrl+Alt+Shift+Super+<name>",
// modifiers always in that order, <name> an xkbcommon keysym name in
// lower case where the keysym has a lower-case form ("Super+l").
struct ShortcutKey {
	std::uint32_t modifiers{};
	std::uint32_t keysym{};

	bool operator==(const ShortcutKey&) const = default;

	[[nodiscard]] bool modifierOnly() const noexcept { return keysym == 0; }
	// Ctrl+Alt+F1..F12 (with or without Super, not with Shift) switch
	// virtual terminals and cannot be rebound
	// (docs/design/Shortcuts.md D2).
	[[nodiscard]] bool reserved() const noexcept;
	[[nodiscard]] std::string toString() const;

	// Returns nullopt for text that is not a valid combination.
	[[nodiscard]] static std::optional<ShortcutKey> parse(
		std::string_view text);
	// The modifier bit a modifier keysym (Shift_L, Control_R, Super_L...)
	// stands for, or 0 for every other keysym.
	[[nodiscard]] static std::uint32_t modifierForKeysym(
		std::uint32_t keysym) noexcept;
};

} // namespace pane
