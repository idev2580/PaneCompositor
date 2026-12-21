// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <array>
#include <cstdint>
#include <linux/input-event-codes.h>
#include <memory>

struct wlr_input_device;
struct wlr_keyboard;
struct xkb_keymap;

namespace pane {

class Server;

class Keyboard final {
public:
	static std::unique_ptr<Keyboard> create(Server& server,
		wlr_input_device* device);
	// The bridge owns the device and supplies its keymap and lifetime.
	static std::unique_ptr<Keyboard> attachRemote(Server& server, wlr_keyboard& device);
	~Keyboard() = default;

	Keyboard(const Keyboard&) = delete;
	Keyboard& operator=(const Keyboard&) = delete;

	[[nodiscard]] bool isVirtual() const noexcept { return isVirtual_; }
	[[nodiscard]] wlr_keyboard* wlrKeyboard() const noexcept {
		return keyboard_;
	}
	// Applies a new compiled keymap to a physical keyboard. No-op for virtual
	// keyboards, which supply their own keymap over zwp_virtual_keyboard_v1.
	bool applyKeymap(xkb_keymap* keymap);

private:
	Keyboard(Server& server, wlr_input_device* device) noexcept;
	bool initialize();
	// Ctrl+Alt+F<N>: fixed, never customizable (docs/design/Shortcuts.md D2).
	bool handleVtSwitch(std::uint32_t keysym);
	// The keysym of the key at shift level 0 in its active layout, so a
	// shortcut matches the same key whatever modifiers are held.
	[[nodiscard]] std::uint32_t baseKeysym(std::uint32_t keycode) const;
	// Whether a key other than `keycode` that is not a modifier is down.
	[[nodiscard]] bool otherKeyHeld(std::uint32_t keycode) const;
	// Returns true when the press was used by a shortcut.
	bool handlePress(std::uint32_t keycode);
	void handleRelease(std::uint32_t keycode);

	static void handleModifiers(wl_listener* listener, void* data);
	static void handleKey(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_{};
	wlr_keyboard* keyboard_{};
	bool isVirtual_{false};
	bool remote_{};
	std::array<bool, KEY_MAX + 1> suppressedKeys_{};
	std::array<bool, KEY_MAX + 1> grabbedKeys_{};
	SignalListener modifiersListener_;
	SignalListener keyListener_;
	SignalListener destroyListener_;
};

} // namespace pane
