#include "pane/Keyboard.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

#include <xkbcommon/xkbcommon-keysyms.h>

namespace pane {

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

bool Keyboard::initialize() {
	xkb_context* context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	if (!context) {
		return false;
	}
	xkb_keymap* keymap = xkb_keymap_new_from_names(context, nullptr,
		XKB_KEYMAP_COMPILE_NO_FLAGS);
	xkb_context_unref(context);
	if (!keymap) {
		return false;
	}
	const bool keymapSet = wlr_keyboard_set_keymap(keyboard_, keymap);
	xkb_keymap_unref(keymap);
	if (!keymapSet) {
		return false;
	}
	wlr_keyboard_set_repeat_info(keyboard_, 25, 600);
	modifiersListener_.connect(keyboard_->events.modifiers);
	keyListener_.connect(keyboard_->events.key);
	destroyListener_.connect(device_->events.destroy);
	wlr_seat_set_keyboard(server_.seat(), keyboard_);
	wlr_log(WLR_INFO, "Configured keyboard %s",
		device_->name ? device_->name : "(unnamed)");
	return true;
}

bool Keyboard::handleShortcut(std::uint32_t keysym) {
	if (keysym == XKB_KEY_Super_L || keysym == XKB_KEY_Super_R) {
		server_.toggleLauncher();
		return true;
	}
	// The default xkeyboard-config keymap (srvr_ctrl(fkey2vt)) turns
	// Ctrl+Alt+F<N> into the XF86Switch_VT_<N> keysym.
	if (keysym >= XKB_KEY_XF86Switch_VT_1 &&
			keysym <= XKB_KEY_XF86Switch_VT_12) {
		return server_.changeVt(keysym - XKB_KEY_XF86Switch_VT_1 + 1);
	}
	const std::uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard_);
	if ((modifiers & WLR_MODIFIER_ALT) == 0U) {
		return false;
	}
	if (keysym == XKB_KEY_Escape) {
		server_.terminate();
		return true;
	}
	if (keysym == XKB_KEY_F1) {
		View* current = server_.viewForSurface(
			server_.seat()->keyboard_state.focused_surface);
		server_.focusNext(current);
		return true;
	}
	return false;
}

void Keyboard::handleModifiers(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& keyboard = SignalListener::owner<Keyboard>(listener);
	if (keyboard.server_.powerManager().inputSuppressed()) {
		// Screens are off: clients get the modifiers when they come back
		// on (PowerManager::setScreenOff -> resendKeyboardModifiers).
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
	} else if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED &&
			event->keycode == KEY_POWER &&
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
		const xkb_keysym_t* symbols = nullptr;
		const int count = xkb_state_key_get_syms(keyboard.keyboard_->xkb_state,
			event->keycode + 8, &symbols);
		for (int index = 0; index < count; ++index) {
			if (keyboard.handleShortcut(symbols[index])) {
				handled = true;
				break;
			}
		}
		if (handled && event->keycode <= KEY_MAX) {
			keyboard.suppressedKeys_[event->keycode] = true;
		}
	}
	if (!handled) {
		wlr_seat_set_keyboard(keyboard.server_.seat(), keyboard.keyboard_);
		wlr_seat_keyboard_notify_key(keyboard.server_.seat(),
			event->time_msec, event->keycode, event->state);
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
