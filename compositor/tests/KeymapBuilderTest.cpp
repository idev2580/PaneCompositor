// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/KeymapBuilder.hpp"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

#include <cassert>

namespace {

using pane::KeymapBuilder;

void testValidation() {
	assert(KeymapBuilder::isValidSourceKey("RALT"));
	assert(KeymapBuilder::isValidSourceKey("CAPS"));
	assert(KeymapBuilder::isValidSourceKey("FK01"));
	assert(!KeymapBuilder::isValidSourceKey(""));
	assert(!KeymapBuilder::isValidSourceKey("ralt"));
	assert(!KeymapBuilder::isValidSourceKey("RALT;"));

	assert(KeymapBuilder::isValidTargetKeysym("Hangul"));
	assert(KeymapBuilder::isValidTargetKeysym("Hangul_Hanja"));
	assert(KeymapBuilder::isValidTargetKeysym("Escape"));
	assert(KeymapBuilder::isValidTargetKeysym("Control_L"));
	assert(KeymapBuilder::isValidTargetKeysym("NoSymbol"));
	assert(!KeymapBuilder::isValidTargetKeysym(""));
	assert(!KeymapBuilder::isValidTargetKeysym("NotARealKeysymName"));
	assert(!KeymapBuilder::isValidTargetKeysym("Hangul } ;"));
}

void testRaltToHangulClearsAltModifier() {
	xkb_keymap* keymap = KeymapBuilder::build({{"RALT", "Hangul"}});
	assert(keymap != nullptr);
	xkb_state* state = xkb_state_new(keymap);
	assert(state != nullptr);

	// Pressing Right Alt (evdev 100 -> XKB 108) must emit Hangul and must NOT
	// activate Mod1 (Alt).
	const xkb_keycode_t raltCode = KEY_RIGHTALT + 8;
	assert(xkb_state_key_get_one_sym(state, raltCode) == XKB_KEY_Hangul);
	xkb_state_update_key(state, raltCode, XKB_KEY_DOWN);
	assert(xkb_state_mod_name_is_active(
			   state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) == 0);
	xkb_state_update_key(state, raltCode, XKB_KEY_UP);

	// Dedicated Hangul key (evdev 122 -> XKB 130) must keep emitting Hangul.
	assert(xkb_state_key_get_one_sym(state, KEY_HANGEUL + 8) == XKB_KEY_Hangul);

	// Left Alt must still activate Mod1.
	const xkb_keycode_t laltCode = KEY_LEFTALT + 8;
	xkb_state_update_key(state, laltCode, XKB_KEY_DOWN);
	assert(xkb_state_mod_name_is_active(
			   state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) == 1);

	xkb_state_unref(state);
	xkb_keymap_unref(keymap);
}

void testCapsToControlAndEscape() {
	{
		xkb_keymap* keymap = KeymapBuilder::build({{"CAPS", "Control_L"}});
		assert(keymap != nullptr);
		xkb_state* state = xkb_state_new(keymap);
		const xkb_keycode_t capsCode = KEY_CAPSLOCK + 8;
		assert(xkb_state_key_get_one_sym(state, capsCode) == XKB_KEY_Control_L);
		xkb_state_update_key(state, capsCode, XKB_KEY_DOWN);
		assert(xkb_state_mod_name_is_active(
				   state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) == 1);
		assert(xkb_state_mod_name_is_active(
				   state, XKB_MOD_NAME_CAPS, XKB_STATE_MODS_EFFECTIVE) == 0);
		xkb_state_unref(state);
		xkb_keymap_unref(keymap);
	}
	{
		xkb_keymap* keymap = KeymapBuilder::build({{"CAPS", "Escape"}});
		assert(keymap != nullptr);
		xkb_state* state = xkb_state_new(keymap);
		const xkb_keycode_t capsCode = KEY_CAPSLOCK + 8;
		assert(xkb_state_key_get_one_sym(state, capsCode) == XKB_KEY_Escape);
		xkb_state_update_key(state, capsCode, XKB_KEY_DOWN);
		assert(xkb_state_mod_name_is_active(
				   state, XKB_MOD_NAME_CAPS, XKB_STATE_MODS_EFFECTIVE) == 0);
		xkb_state_unref(state);
		xkb_keymap_unref(keymap);
	}
}

void testInvalidRemapsReturnNull() {
	assert(KeymapBuilder::build({{"BAD!", "Hangul"}}) == nullptr);
	assert(KeymapBuilder::build({{"RALT", "NoSuchSym"}}) == nullptr);
}

} // namespace

int main() {
	testValidation();
	testRaltToHangulClearsAltModifier();
	testCapsToControlAndEscape();
	testInvalidRemapsReturnNull();
	return 0;
}
