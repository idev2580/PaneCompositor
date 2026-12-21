// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShortcutKey.hpp"

#include <xkbcommon/xkbcommon.h>

#include <array>
#include <cctype>
#include <vector>

namespace pane {
namespace {

struct ModifierName {
	std::uint32_t bit;
	std::string_view name;
};

// Text order of the modifiers.
constexpr std::array<ModifierName, 4> modifierNames{{
	{ShortcutModifier::ctrl, "Ctrl"},
	{ShortcutModifier::alt, "Alt"},
	{ShortcutModifier::shift, "Shift"},
	{ShortcutModifier::super, "Super"},
}};

bool equalsIgnoringCase(std::string_view left, std::string_view right) {
	if (left.size() != right.size()) {
		return false;
	}
	for (std::size_t index = 0; index < left.size(); ++index) {
		if (std::tolower(static_cast<unsigned char>(left[index])) !=
				std::tolower(static_cast<unsigned char>(right[index]))) {
			return false;
		}
	}
	return true;
}

std::uint32_t modifierForName(std::string_view token) {
	for (const ModifierName& modifier : modifierNames) {
		if (equalsIgnoringCase(token, modifier.name)) {
			return modifier.bit;
		}
	}
	return 0;
}

std::vector<std::string_view> splitPlus(std::string_view text) {
	std::vector<std::string_view> tokens;
	std::size_t start = 0;
	for (;;) {
		const std::size_t plus = text.find('+', start);
		tokens.push_back(text.substr(start, plus - start));
		if (plus == std::string_view::npos) {
			return tokens;
		}
		start = plus + 1;
	}
}

xkb_keysym_t keysymFromName(std::string_view name) {
	const std::string terminated{name};
	// xkbcommon documentation: look the name up case-sensitively first and
	// fall back to the case-insensitive lookup only when that fails.
	xkb_keysym_t keysym =
		xkb_keysym_from_name(terminated.c_str(), XKB_KEYSYM_NO_FLAGS);
	if (keysym == XKB_KEY_NoSymbol) {
		keysym = xkb_keysym_from_name(
			terminated.c_str(), XKB_KEYSYM_CASE_INSENSITIVE);
	}
	return keysym;
}

} // namespace

bool ShortcutKey::reserved() const noexcept {
	// The keymap's CTRL+ALT key type turns F1..F12 into XF86Switch_VT_<N>
	// whenever Ctrl and Alt are down without Shift; other modifiers such
	// as Super do not change that, so those combinations never reach the
	// shortcut table either.
	constexpr std::uint32_t ctrlAlt =
		ShortcutModifier::ctrl | ShortcutModifier::alt;
	return (modifiers & ctrlAlt) == ctrlAlt &&
		(modifiers & ShortcutModifier::shift) == 0U &&
		keysym >= XKB_KEY_F1 && keysym <= XKB_KEY_F12;
}

std::string ShortcutKey::toString() const {
	std::string text;
	for (const ModifierName& modifier : modifierNames) {
		if ((modifiers & modifier.bit) != 0U) {
			if (!text.empty()) {
				text += '+';
			}
			text += modifier.name;
		}
	}
	if (keysym == XKB_KEY_NoSymbol) {
		return text;
	}
	std::array<char, 64> name{};
	const int length = xkb_keysym_get_name(keysym, name.data(), name.size());
	if (length < 0) {
		return {};
	}
	if (!text.empty()) {
		text += '+';
	}
	text += name.data();
	return text;
}

std::optional<ShortcutKey> ShortcutKey::parse(std::string_view text) {
	if (text.empty()) {
		return std::nullopt;
	}
	const std::vector<std::string_view> tokens = splitPlus(text);
	ShortcutKey key;
	for (std::size_t index = 0; index < tokens.size(); ++index) {
		const std::string_view token = tokens[index];
		if (token.empty()) {
			return std::nullopt;
		}
		const std::uint32_t bit = modifierForName(token);
		if (bit != 0U) {
			if ((key.modifiers & bit) != 0U) {
				return std::nullopt;
			}
			key.modifiers |= bit;
			continue;
		}
		// Only the last token may be a key.
		if (index + 1 != tokens.size()) {
			return std::nullopt;
		}
		const xkb_keysym_t keysym = keysymFromName(token);
		if (keysym == XKB_KEY_NoSymbol || modifierForKeysym(keysym) != 0U) {
			return std::nullopt;
		}
		key.keysym = xkb_keysym_to_lower(keysym);
	}
	if (key.keysym == XKB_KEY_NoSymbol && key.modifiers == 0U) {
		return std::nullopt;
	}
	return key;
}

std::uint32_t ShortcutKey::modifierForKeysym(std::uint32_t keysym) noexcept {
	switch (keysym) {
	case XKB_KEY_Shift_L:
	case XKB_KEY_Shift_R:
		return ShortcutModifier::shift;
	case XKB_KEY_Control_L:
	case XKB_KEY_Control_R:
		return ShortcutModifier::ctrl;
	case XKB_KEY_Alt_L:
	case XKB_KEY_Alt_R:
	case XKB_KEY_Meta_L:
	case XKB_KEY_Meta_R:
		return ShortcutModifier::alt;
	case XKB_KEY_Super_L:
	case XKB_KEY_Super_R:
		return ShortcutModifier::super;
	default:
		return 0;
	}
}

} // namespace pane
