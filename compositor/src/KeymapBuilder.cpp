// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/KeymapBuilder.hpp"

#include <xkbcommon/xkbcommon.h>

#include <cctype>
#include <sstream>

namespace pane {
namespace {

std::string_view modifierNameForKeysym(std::string_view keysym) noexcept {
	if (keysym == "Shift_L" || keysym == "Shift_R") {
		return "Shift";
	}
	if (keysym == "Caps_Lock") {
		return "Lock";
	}
	if (keysym == "Control_L" || keysym == "Control_R") {
		return "Control";
	}
	if (keysym == "Alt_L" || keysym == "Alt_R" || keysym == "Meta_L" ||
			keysym == "Meta_R") {
		return "Mod1";
	}
	if (keysym == "Num_Lock") {
		return "Mod2";
	}
	if (keysym == "Super_L" || keysym == "Super_R") {
		return "Mod4";
	}
	return {};
}

bool isSingleAsciiLower(std::string_view keysym) noexcept {
	return keysym.size() == 1 && keysym[0] >= 'a' && keysym[0] <= 'z';
}

} // namespace

bool KeymapBuilder::isValidSourceKey(std::string_view key) noexcept {
	if (key.empty() || key.size() > 8) {
		return false;
	}
	for (const char ch : key) {
		const unsigned char uc = static_cast<unsigned char>(ch);
		if (!(std::isupper(uc) || std::isdigit(uc) || ch == '_')) {
			return false;
		}
	}
	return true;
}

bool KeymapBuilder::isValidTargetKeysym(std::string_view keysym) {
	if (keysym.empty() || keysym.size() > 48) {
		return false;
	}
	for (const char ch : keysym) {
		const unsigned char uc = static_cast<unsigned char>(ch);
		if (!(std::isalnum(uc) || ch == '_')) {
			return false;
		}
	}
	if (keysym == "NoSymbol") {
		return true;
	}
	const std::string terminated{keysym};
	return xkb_keysym_from_name(terminated.c_str(), XKB_KEYSYM_NO_FLAGS) !=
		XKB_KEY_NoSymbol;
}

bool KeymapBuilder::isValidRemaps(const RemapMap& remaps) {
	for (const auto& [from, to] : remaps) {
		if (!isValidSourceKey(from) || !isValidTargetKeysym(to)) {
			return false;
		}
	}
	return true;
}

xkb_keymap* KeymapBuilder::build(const RemapMap& remaps) {
	if (!isValidRemaps(remaps)) {
		return nullptr;
	}
	xkb_context* context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	if (!context) {
		return nullptr;
	}
	if (remaps.empty()) {
		xkb_keymap* keymap = xkb_keymap_new_from_names(
			context, nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS);
		xkb_context_unref(context);
		return keymap;
	}

	std::ostringstream xkb;
	xkb << "xkb_keymap {\n"
		   "    xkb_keycodes { include \"evdev+aliases(qwerty)\" };\n"
		   "    xkb_types    { include \"complete\" };\n"
		   "    xkb_compat   { include \"complete\" };\n"
		   "    xkb_symbols  {\n"
		   "        include \"pc+us+inet(evdev)\"\n";
	for (const auto& [from, to] : remaps) {
		if (isSingleAsciiLower(to)) {
			const char upper = static_cast<char>(std::toupper(
				static_cast<unsigned char>(to[0])));
			xkb << "        replace key <" << from
				<< "> { [ " << to << ", " << upper << " ] };\n";
		} else {
			xkb << "        replace key <" << from
				<< "> { type[Group1] = \"ONE_LEVEL\", symbols[Group1] = [ "
				<< to << " ] };\n";
		}
		xkb << "        modifier_map None { <" << from << "> };\n";
		const std::string_view mod = modifierNameForKeysym(to);
		if (!mod.empty()) {
			xkb << "        modifier_map " << mod << " { <" << from
				<< "> };\n";
		}
	}
	xkb << "    };\n"
		   "};\n";

	const std::string text = xkb.str();
	xkb_keymap* keymap = xkb_keymap_new_from_string(context, text.c_str(),
		XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
	xkb_context_unref(context);
	return keymap;
}

} // namespace pane
