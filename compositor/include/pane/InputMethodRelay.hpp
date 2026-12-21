// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <list>
#include <memory>

struct wl_global;
struct wlr_input_device;
struct wlr_input_method_keyboard_grab_v2;
struct wlr_input_method_manager_v2;
struct wlr_input_method_v2;
struct wlr_keyboard;
struct wlr_keyboard_key_event;
struct wlr_surface;
struct wlr_text_input_manager_v3;
struct wlr_text_input_v3;
struct wlr_virtual_keyboard_manager_v1;

namespace pane {

class InputMethodPopup;
class Server;

// Bridges Wayland clients (zwp_text_input_v3) with the active input method
// (zwp_input_method_v2) and exposes zwp_virtual_keyboard_v1 so IMEs such as
// Fcitx 5 and IBus can inject key events back to focused applications.
class InputMethodRelay final {
public:
	static std::unique_ptr<InputMethodRelay> create(Server& server,
		bool createVirtualKeyboardManager);
	~InputMethodRelay();

	InputMethodRelay(const InputMethodRelay&) = delete;
	InputMethodRelay& operator=(const InputMethodRelay&) = delete;

	[[nodiscard]] wlr_text_input_v3* activeTextInput() const noexcept {
		return activeTextInput_;
	}
	[[nodiscard]] bool textInputActive() const noexcept {
		return activeTextInput_ != nullptr;
	}
	[[nodiscard]] bool hasKeyboardGrab() const noexcept {
		return keyboardGrab_ != nullptr;
	}
	// True when `device` is a zwp_virtual_keyboard_v1 created by the same
	// Wayland client that currently owns zwp_input_method_v2 (e.g. Fcitx 5
	// re-injecting an unconsumed key). Only that client's virtual keyboard
	// must bypass keyboard_grab to avoid feedback loops; a separate OSK
	// client's virtual keyboard is routed into keyboard_grab like a physical
	// keyboard so Fcitx 5 can compose its keystrokes.
	[[nodiscard]] bool isOwnVirtualKeyboard(
		wlr_input_device* device) const noexcept;
	// Forwards a keyboard key event to the active input method keyboard grab.
	// Returns false when no grab is active.
	bool forwardKey(wlr_keyboard* keyboard,
		const wlr_keyboard_key_event& event);
	// Forwards physical keyboard modifiers to the active input method
	// keyboard grab. Returns false when no grab is active.
	bool forwardModifiers(wlr_keyboard* keyboard);

	// Re-syncs the grabbed keyboard's keymap with the active input method.
	void refreshGrabKeyboard();

	void updatePopups();
	void removePopup(InputMethodPopup& popup);
	[[nodiscard]] const wl_global* virtualKeyboardGlobal() const noexcept;

private:
	struct TextInput {
		InputMethodRelay* relay{};
		wlr_text_input_v3* input{};
		SignalListener enableListener;
		SignalListener commitListener;
		SignalListener disableListener;
		SignalListener destroyListener;

		TextInput(InputMethodRelay& owner, wlr_text_input_v3* textInput) noexcept;
		~TextInput();
	};

	InputMethodRelay(Server& server,
		bool createVirtualKeyboardManager) noexcept;
	bool initialize();

	void sendStateToInputMethod();
	void deactivateInputMethod();
	void removeTextInput(TextInput& target);
	void updateFocus(wlr_surface* newSurface);

	static void handleNewTextInput(wl_listener* listener, void* data);
	static void handleNewInputMethod(wl_listener* listener, void* data);
	static void handleNewVirtualKeyboard(wl_listener* listener, void* data);
	static void handleFocusChange(wl_listener* listener, void* data);

	static void handleInputMethodCommit(wl_listener* listener, void* data);
	static void handleInputMethodGrabKeyboard(wl_listener* listener, void* data);
	static void handleInputMethodNewPopup(wl_listener* listener, void* data);
	static void handleInputMethodDestroy(wl_listener* listener, void* data);
	static void handleKeyboardGrabDestroy(wl_listener* listener, void* data);

	static void handleTextInputEnable(wl_listener* listener, void* data);
	static void handleTextInputCommit(wl_listener* listener, void* data);
	static void handleTextInputDisable(wl_listener* listener, void* data);
	static void handleTextInputDestroy(wl_listener* listener, void* data);

	Server& server_;
	bool createVirtualKeyboardManager_{true};
	wlr_text_input_manager_v3* textInputManager_{};
	wlr_input_method_manager_v2* inputMethodManager_{};
	wlr_virtual_keyboard_manager_v1* virtualKeyboardManager_{};
	wlr_input_method_v2* inputMethod_{};
	wlr_input_method_keyboard_grab_v2* keyboardGrab_{};
	wlr_text_input_v3* activeTextInput_{};

	std::list<std::unique_ptr<TextInput>> textInputs_;
	std::list<std::unique_ptr<InputMethodPopup>> popups_;

	SignalListener newTextInputListener_;
	SignalListener newInputMethodListener_;
	SignalListener newVirtualKeyboardListener_;
	SignalListener focusChangeListener_;
	SignalListener inputMethodCommitListener_;
	SignalListener inputMethodGrabKeyboardListener_;
	SignalListener inputMethodNewPopupListener_;
	SignalListener inputMethodDestroyListener_;
	SignalListener keyboardGrabDestroyListener_;
};

} // namespace pane
