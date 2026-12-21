// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Keyboard.hpp"

#include "pane/InputMethodRelay.hpp"
#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/ShortcutKey.hpp"
#include "pane/Shortcuts.hpp"
#include "pane/Wlroots.hpp"

#include <xkbcommon/xkbcommon-keysyms.h>

namespace pane {
namespace {

const char* mediaKeyActionForKeysym(std::uint32_t keysym) noexcept {
	switch (keysym) {
	case XKB_KEY_XF86AudioRaiseVolume:
		return "volume_up";
	case XKB_KEY_XF86AudioLowerVolume:
		return "volume_down";
	case XKB_KEY_XF86AudioMute:
		return "volume_mute";
	case XKB_KEY_XF86MonBrightnessUp:
		return "brightness_up";
	case XKB_KEY_XF86MonBrightnessDown:
		return "brightness_down";
	default:
		return nullptr;
	}
}

} // namespace

static_assert(ShortcutModifier::shift == WLR_MODIFIER_SHIFT);
static_assert(ShortcutModifier::ctrl == WLR_MODIFIER_CTRL);
static_assert(ShortcutModifier::alt == WLR_MODIFIER_ALT);
static_assert(ShortcutModifier::super == WLR_MODIFIER_LOGO);

Keyboard::Keyboard(Server& server, wlr_input_device* device) noexcept
	: server_{server}, device_{device},
	  keyboard_{wlr_keyboard_from_input_device(device)},
	  modifiersListener_{this, &Keyboard::handleModifiers},
	  keyListener_{this, &Keyboard::handleKey},
	  destroyListener_{this, &Keyboard::handleDestroy} {}

std::unique_ptr<Keyboard> Keyboard::create(Server& server,
		wlr_input_device* device) {
	auto keyboard = std::unique_ptr<Keyboard>{new Keyboard{server, device}};
	return keyboard->initialize() ? std::move(keyboard) : nullptr;
}

std::unique_ptr<Keyboard> Keyboard::attachRemote(Server& server, wlr_keyboard& device) {
	auto keyboard = std::unique_ptr<Keyboard>{new Keyboard{server, &device.base}};
	keyboard->remote_ = true;
	keyboard->isVirtual_ = true;
	keyboard->modifiersListener_.connect(device.events.modifiers);
	keyboard->keyListener_.connect(device.events.key);
	return keyboard;
}

bool Keyboard::initialize() {
	isVirtual_ = wlr_input_device_get_virtual_keyboard(device_) != nullptr;
	if (!isVirtual_ || !keyboard_->keymap) {
		xkb_keymap* keymap = server_.buildKeyboardKeymap();
		if (!keymap) {
			return false;
		}
		const bool keymapSet = wlr_keyboard_set_keymap(keyboard_, keymap);
		xkb_keymap_unref(keymap);
		if (!keymapSet) {
			return false;
		}
	}
	wlr_keyboard_set_repeat_info(keyboard_, 25, 600);
	modifiersListener_.connect(keyboard_->events.modifiers);
	keyListener_.connect(keyboard_->events.key);
	destroyListener_.connect(device_->events.destroy);
	if (!isVirtual_) {
		wlr_seat_set_keyboard(server_.seat(), keyboard_);
	}
	wlr_log(WLR_INFO, "Configured %skeyboard %s",
		isVirtual_ ? "virtual " : "",
		device_->name ? device_->name : "(unnamed)");
	return true;
}

bool Keyboard::applyKeymap(xkb_keymap* keymap) {
	if (isVirtual_ || !keyboard_ || !keymap) {
		return false;
	}
	if (!wlr_keyboard_set_keymap(keyboard_, keymap)) {
		return false;
	}
	if (wlr_seat_get_keyboard(server_.seat()) == keyboard_) {
		wlr_seat_set_keyboard(server_.seat(), keyboard_);
	}
	return true;
}

bool Keyboard::handleVtSwitch(std::uint32_t keysym) {
	// The default xkeyboard-config keymap (srvr_ctrl(fkey2vt)) turns
	// Ctrl+Alt+F<N> into the XF86Switch_VT_<N> keysym.
	if (keysym >= XKB_KEY_XF86Switch_VT_1 &&
			keysym <= XKB_KEY_XF86Switch_VT_12) {
		return server_.changeVt(keysym - XKB_KEY_XF86Switch_VT_1 + 1);
	}
	return false;
}

std::uint32_t Keyboard::baseKeysym(std::uint32_t keycode) const {
	xkb_state* state = keyboard_->xkb_state;
	const xkb_keycode_t xkbKeycode = keycode + 8;
	const xkb_layout_index_t layout =
		xkb_state_key_get_layout(state, xkbKeycode);
	if (layout == XKB_LAYOUT_INVALID) {
		return XKB_KEY_NoSymbol;
	}
	const xkb_keysym_t* symbols = nullptr;
	const int count = xkb_keymap_key_get_syms_by_level(
		keyboard_->keymap, xkbKeycode, layout, 0, &symbols);
	if (count < 1 || !symbols) {
		return XKB_KEY_NoSymbol;
	}
	return xkb_keysym_to_lower(symbols[0]);
}

bool Keyboard::otherKeyHeld(std::uint32_t keycode) const {
	// wlroots adds the key to keycodes before emitting its key event.
	for (std::size_t index = 0; index < keyboard_->num_keycodes; ++index) {
		const std::uint32_t held = keyboard_->keycodes[index];
		if (held != keycode &&
				ShortcutKey::modifierForKeysym(baseKeysym(held)) == 0U) {
			return true;
		}
	}
	return false;
}

bool Keyboard::handlePress(std::uint32_t keycode) {
	Shortcuts& shortcuts = server_.shortcuts();
	const xkb_keysym_t* symbols = nullptr;
	const int count = xkb_state_key_get_syms(keyboard_->xkb_state,
		keycode + 8, &symbols);
	for (int index = 0; index < count; ++index) {
		if (!remote_ && handleVtSwitch(symbols[index])) {
			shortcuts.cancelModifierOnly();
			return true;
		}
	}
	const std::uint32_t keysym = baseKeysym(keycode);
	// wlroots updates the modifier state after emitting the key event, so
	// this is the state before the key went down.
	const std::uint32_t held =
		wlr_keyboard_get_modifiers(keyboard_) & shortcutModifierMask;
	if (server_.sessionLocked()) {
		if (held == 0U) {
			if (const char* action = mediaKeyActionForKeysym(keysym)) {
				server_.emitMediaKey(action);
				return true;
			}
		}
		return false;
	}
	const std::uint32_t modifier = ShortcutKey::modifierForKeysym(keysym);
	if (modifier != 0U) {
		shortcuts.handleModifierPress(
			modifier, held == 0U && !otherKeyHeld(keycode));
		return false;
	}
	shortcuts.cancelModifierOnly();
	if (keysym == XKB_KEY_NoSymbol) {
		return false;
	}
	return shortcuts.handleKeyPress(ShortcutKey{held, keysym});
}

void Keyboard::handleRelease(std::uint32_t keycode) {
	if (ShortcutKey::modifierForKeysym(baseKeysym(keycode)) != 0U) {
		server_.shortcuts().handleModifierRelease();
	}
}

void Keyboard::handleModifiers(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& keyboard = SignalListener::owner<Keyboard>(listener);
	if (keyboard.server_.powerManager().inputSuppressed()) {
		// Screens are off: clients get the modifiers when they come back
		// on (PowerManager::setScreenOff -> resendKeyboardModifiers).
		return;
	}
	// Modifiers from physical keyboards and external OSK virtual keyboards go
	// to the active input method grab; only the IME client's own virtual
	// keyboard bypasses the grab so the IME never feeds back into itself.
	if (auto* relay = keyboard.server_.inputMethodRelay();
			relay && !relay->isOwnVirtualKeyboard(keyboard.device_) &&
			relay->forwardModifiers(keyboard.keyboard_)) {
		return;
	}
	wlr_seat_set_keyboard(keyboard.server_.seat(), keyboard.keyboard_);
	wlr_seat_keyboard_notify_modifiers(keyboard.server_.seat(),
		&keyboard.keyboard_->modifiers);
}

void Keyboard::handleKey(wl_listener* listener, void* data) {
	auto& keyboard = SignalListener::owner<Keyboard>(listener);
	auto* event = static_cast<wlr_keyboard_key_event*>(data);
	bool handled = false;
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		keyboard.server_.powerManager().noteActivity();
	}
	if (event->keycode <= KEY_MAX &&
			event->state == WL_KEYBOARD_KEY_STATE_RELEASED &&
			keyboard.suppressedKeys_[event->keycode]) {
		keyboard.suppressedKeys_[event->keycode] = false;
		handled = true;
	} else if (event->keycode <= KEY_MAX &&
			event->state == WL_KEYBOARD_KEY_STATE_RELEASED &&
			keyboard.grabbedKeys_[event->keycode]) {
		keyboard.grabbedKeys_[event->keycode] = false;
		if (auto* relay = keyboard.server_.inputMethodRelay()) {
			relay->forwardKey(keyboard.keyboard_, *event);
		}
		handled = true;
	} else if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED &&
			!keyboard.remote_ && event->keycode == KEY_POWER &&
			keyboard.server_.powerManager().handlePowerKey()) {
		// Matched by evdev code, not keysym: the power key is KEY_POWER
		// whatever the keymap says.
		handled = true;
		keyboard.suppressedKeys_[event->keycode] = true;
	} else if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED &&
			keyboard.server_.powerManager().wakeOnInput()) {
		// The press woke the screens: drop it and its release.
		handled = true;
		if (event->keycode <= KEY_MAX) {
			keyboard.suppressedKeys_[event->keycode] = true;
		}
	} else if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
		handled = keyboard.handlePress(event->keycode);
		if (handled && event->keycode <= KEY_MAX) {
			keyboard.suppressedKeys_[event->keycode] = true;
		} else if (!handled) {
			if (auto* relay = keyboard.server_.inputMethodRelay();
					relay && !relay->isOwnVirtualKeyboard(keyboard.device_) &&
					relay->forwardKey(keyboard.keyboard_, *event)) {
				handled = true;
				if (event->keycode <= KEY_MAX) {
					keyboard.grabbedKeys_[event->keycode] = true;
				}
			}
		}
	}
	if (!handled) {
		wlr_seat_set_keyboard(keyboard.server_.seat(), keyboard.keyboard_);
		wlr_seat_keyboard_notify_key(keyboard.server_.seat(),
			event->time_msec, event->keycode, event->state);
	}
	// A modifier-only shortcut runs after the release reached the client
	// that saw the press, in case the action moves keyboard focus.
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		keyboard.handleRelease(event->keycode);
	}
}

void Keyboard::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& keyboard = SignalListener::owner<Keyboard>(listener);
	Server& server = keyboard.server_;
	keyboard.keyboard_ = nullptr;
	keyboard.device_ = nullptr;
	server.removeKeyboard(keyboard);
}

} // namespace pane
