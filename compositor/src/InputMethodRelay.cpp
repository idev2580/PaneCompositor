// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputMethodRelay.hpp"

#include "pane/InputMethodPopup.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {

InputMethodRelay::TextInput::TextInput(InputMethodRelay& owner,
		wlr_text_input_v3* textInput) noexcept
	: relay{&owner}, input{textInput},
	  enableListener{this, &InputMethodRelay::handleTextInputEnable},
	  commitListener{this, &InputMethodRelay::handleTextInputCommit},
	  disableListener{this, &InputMethodRelay::handleTextInputDisable},
	  destroyListener{this, &InputMethodRelay::handleTextInputDestroy} {
	enableListener.connect(input->events.enable);
	commitListener.connect(input->events.commit);
	disableListener.connect(input->events.disable);
	destroyListener.connect(input->events.destroy);
}

InputMethodRelay::TextInput::~TextInput() {
	enableListener.disconnect();
	commitListener.disconnect();
	disableListener.disconnect();
	destroyListener.disconnect();
}

InputMethodRelay::InputMethodRelay(Server& server,
		bool createVirtualKeyboardManager) noexcept
	: server_{server},
	  createVirtualKeyboardManager_{createVirtualKeyboardManager},
	  newTextInputListener_{this, &InputMethodRelay::handleNewTextInput},
	  newInputMethodListener_{this, &InputMethodRelay::handleNewInputMethod},
	  newVirtualKeyboardListener_{
		  this, &InputMethodRelay::handleNewVirtualKeyboard},
	  focusChangeListener_{this, &InputMethodRelay::handleFocusChange},
	  inputMethodCommitListener_{
		  this, &InputMethodRelay::handleInputMethodCommit},
	  inputMethodGrabKeyboardListener_{
		  this, &InputMethodRelay::handleInputMethodGrabKeyboard},
	  inputMethodNewPopupListener_{
		  this, &InputMethodRelay::handleInputMethodNewPopup},
	  inputMethodDestroyListener_{
		  this, &InputMethodRelay::handleInputMethodDestroy},
	  keyboardGrabDestroyListener_{
		  this, &InputMethodRelay::handleKeyboardGrabDestroy} {}

std::unique_ptr<InputMethodRelay> InputMethodRelay::create(Server& server,
		bool createVirtualKeyboardManager) {
	auto relay = std::unique_ptr<InputMethodRelay>{
		new InputMethodRelay{server, createVirtualKeyboardManager}};
	return relay->initialize() ? std::move(relay) : nullptr;
}

bool InputMethodRelay::initialize() {
	textInputManager_ = wlr_text_input_manager_v3_create(server_.display());
	inputMethodManager_ =
		wlr_input_method_manager_v2_create(server_.display());
	if (!textInputManager_ || !inputMethodManager_) {
		return false;
	}
	if (createVirtualKeyboardManager_) {
		virtualKeyboardManager_ =
			wlr_virtual_keyboard_manager_v1_create(server_.display());
		if (!virtualKeyboardManager_) {
			return false;
		}
		newVirtualKeyboardListener_.connect(
			virtualKeyboardManager_->events.new_virtual_keyboard);
	}
	newTextInputListener_.connect(textInputManager_->events.new_text_input);
	newInputMethodListener_.connect(
		inputMethodManager_->events.new_input_method);
	focusChangeListener_.connect(
		server_.seat()->keyboard_state.events.focus_change);
	return true;
}

InputMethodRelay::~InputMethodRelay() {
	newTextInputListener_.disconnect();
	newInputMethodListener_.disconnect();
	newVirtualKeyboardListener_.disconnect();
	focusChangeListener_.disconnect();
	inputMethodCommitListener_.disconnect();
	inputMethodGrabKeyboardListener_.disconnect();
	inputMethodNewPopupListener_.disconnect();
	inputMethodDestroyListener_.disconnect();
	keyboardGrabDestroyListener_.disconnect();
	popups_.clear();
	textInputs_.clear();
}

bool InputMethodRelay::isOwnVirtualKeyboard(
		wlr_input_device* device) const noexcept {
	if (!device || !inputMethod_ || !inputMethod_->resource) {
		return false;
	}
	wlr_virtual_keyboard_v1* vk =
		wlr_input_device_get_virtual_keyboard(device);
	if (!vk || !vk->resource) {
		return false;
	}
	return wl_resource_get_client(vk->resource) ==
		wl_resource_get_client(inputMethod_->resource);
}

// An IME may still hold its keyboard grab after text-input deactivation.
// Lock input must stay with the lock surface, including modifiers.
bool InputMethodRelay::forwardKey(wlr_keyboard* keyboard,
		const wlr_keyboard_key_event& event) {
	if (!keyboardGrab_ || !keyboard || server_.sessionLocked()) {
		return false;
	}
	if (keyboardGrab_->keyboard != keyboard) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(keyboardGrab_, keyboard);
	}
	wlr_input_method_keyboard_grab_v2_send_key(
		keyboardGrab_, event.time_msec, event.keycode, event.state);
	return true;
}

bool InputMethodRelay::forwardModifiers(wlr_keyboard* keyboard) {
	if (!keyboardGrab_ || !keyboard || server_.sessionLocked()) {
		return false;
	}
	if (keyboardGrab_->keyboard != keyboard) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(keyboardGrab_, keyboard);
	}
	wlr_input_method_keyboard_grab_v2_send_modifiers(
		keyboardGrab_, &keyboard->modifiers);
	return true;
}

void InputMethodRelay::refreshGrabKeyboard() {
	if (!keyboardGrab_) {
		return;
	}
	wlr_keyboard* physical = server_.physicalKeyboard();
	wlr_input_method_keyboard_grab_v2_set_keyboard(keyboardGrab_, nullptr);
	if (physical) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(keyboardGrab_, physical);
	}
}

void InputMethodRelay::updatePopups() {
	for (const auto& popup : popups_) {
		popup->updatePosition();
	}
}

void InputMethodRelay::removePopup(InputMethodPopup& popup) {
	const auto it = std::find_if(popups_.begin(), popups_.end(),
		[&popup](const auto& item) { return item.get() == &popup; });
	if (it != popups_.end()) {
		popups_.erase(it);
	}
}

const wl_global* InputMethodRelay::virtualKeyboardGlobal() const noexcept {
	return virtualKeyboardManager_ ? virtualKeyboardManager_->global : nullptr;
}

void InputMethodRelay::sendStateToInputMethod() {
	if (!inputMethod_ || !activeTextInput_) {
		return;
	}
	if ((activeTextInput_->active_features &
			WLR_TEXT_INPUT_V3_FEATURE_SURROUNDING_TEXT) != 0U) {
		wlr_input_method_v2_send_surrounding_text(inputMethod_,
			activeTextInput_->current.surrounding.text,
			activeTextInput_->current.surrounding.cursor,
			activeTextInput_->current.surrounding.anchor);
	}
	wlr_input_method_v2_send_text_change_cause(
		inputMethod_, activeTextInput_->current.text_change_cause);
	if ((activeTextInput_->active_features &
			WLR_TEXT_INPUT_V3_FEATURE_CONTENT_TYPE) != 0U) {
		wlr_input_method_v2_send_content_type(inputMethod_,
			activeTextInput_->current.content_type.hint,
			activeTextInput_->current.content_type.purpose);
	}
	wlr_input_method_v2_send_done(inputMethod_);
	updatePopups();
}

void InputMethodRelay::deactivateInputMethod() {
	const bool wasActive = activeTextInput_ != nullptr;
	activeTextInput_ = nullptr;
	if (inputMethod_ && inputMethod_->client_active) {
		wlr_input_method_v2_send_deactivate(inputMethod_);
		wlr_input_method_v2_send_done(inputMethod_);
	}
	updatePopups();
	if (wasActive) {
		server_.updateOskVisibility();
	}
}

void InputMethodRelay::removeTextInput(TextInput& target) {
	const auto it = std::find_if(textInputs_.begin(), textInputs_.end(),
		[&target](const auto& item) { return item.get() == &target; });
	if (it != textInputs_.end()) {
		textInputs_.erase(it);
	}
}

void InputMethodRelay::updateFocus(wlr_surface* newSurface) {
	if (activeTextInput_ && activeTextInput_->focused_surface != newSurface) {
		deactivateInputMethod();
	}
	wl_client* focusedClient =
		newSurface ? wl_resource_get_client(newSurface->resource) : nullptr;
	for (const auto& entry : textInputs_) {
		wlr_text_input_v3* ti = entry->input;
		if (ti->focused_surface && ti->focused_surface != newSurface) {
			wlr_text_input_v3_send_leave(ti);
		}
		if (newSurface && ti->focused_surface != newSurface &&
				wl_resource_get_client(ti->resource) == focusedClient) {
			wlr_text_input_v3_send_enter(ti, newSurface);
		}
	}
}

void InputMethodRelay::handleNewTextInput(wl_listener* listener, void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* ti = static_cast<wlr_text_input_v3*>(data);
	if (ti->seat != relay.server_.seat()) {
		return;
	}
	relay.textInputs_.push_back(std::make_unique<TextInput>(relay, ti));
	wlr_surface* focused =
		relay.server_.seat()->keyboard_state.focused_surface;
	if (focused && wl_resource_get_client(ti->resource) ==
			wl_resource_get_client(focused->resource)) {
		wlr_text_input_v3_send_enter(ti, focused);
	}
}

void InputMethodRelay::handleNewInputMethod(wl_listener* listener, void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* im = static_cast<wlr_input_method_v2*>(data);
	if (im->seat != relay.server_.seat() || relay.inputMethod_ != nullptr) {
		wlr_input_method_v2_send_unavailable(im);
		return;
	}
	relay.inputMethod_ = im;
	relay.inputMethodCommitListener_.connect(im->events.commit);
	relay.inputMethodGrabKeyboardListener_.connect(im->events.grab_keyboard);
	relay.inputMethodNewPopupListener_.connect(im->events.new_popup_surface);
	relay.inputMethodDestroyListener_.connect(im->events.destroy);
	wlr_log(WLR_INFO, "Input method connected on seat");
	if (relay.activeTextInput_) {
		wlr_input_method_v2_send_activate(relay.inputMethod_);
		relay.sendStateToInputMethod();
	}
}

void InputMethodRelay::handleNewVirtualKeyboard(wl_listener* listener,
		void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* keyboard = static_cast<wlr_virtual_keyboard_v1*>(data);
	relay.server_.addInputDevice(&keyboard->keyboard.base);
}

void InputMethodRelay::handleFocusChange(wl_listener* listener, void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* event = static_cast<wlr_seat_keyboard_focus_change_event*>(data);
	relay.updateFocus(event->new_surface);
}

void InputMethodRelay::handleInputMethodCommit(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	if (!relay.inputMethod_ || !relay.inputMethod_->client_active ||
			!relay.activeTextInput_) {
		return;
	}
	const wlr_input_method_v2_state& state = relay.inputMethod_->current;
	if (state.preedit.text) {
		wlr_text_input_v3_send_preedit_string(relay.activeTextInput_,
			state.preedit.text, state.preedit.cursor_begin,
			state.preedit.cursor_end);
	}
	if (state.commit_text) {
		wlr_text_input_v3_send_commit_string(
			relay.activeTextInput_, state.commit_text);
	}
	if (state.delete_.before_length != 0U || state.delete_.after_length != 0U) {
		wlr_text_input_v3_send_delete_surrounding_text(relay.activeTextInput_,
			state.delete_.before_length, state.delete_.after_length);
	}
	wlr_text_input_v3_send_done(relay.activeTextInput_);
}

void InputMethodRelay::handleInputMethodGrabKeyboard(wl_listener* listener,
		void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* grab = static_cast<wlr_input_method_keyboard_grab_v2*>(data);
	relay.keyboardGrabDestroyListener_.disconnect();
	relay.keyboardGrab_ = grab;
	relay.keyboardGrabDestroyListener_.connect(grab->events.destroy);
	if (wlr_keyboard* physical = relay.server_.physicalKeyboard()) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(grab, physical);
	}
}

void InputMethodRelay::handleInputMethodNewPopup(wl_listener* listener,
		void* data) {
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	auto* surface = static_cast<wlr_input_popup_surface_v2*>(data);
	if (auto popup = InputMethodPopup::create(relay.server_, relay, surface)) {
		relay.popups_.push_back(std::move(popup));
	}
}

void InputMethodRelay::handleInputMethodDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	relay.inputMethodCommitListener_.disconnect();
	relay.inputMethodGrabKeyboardListener_.disconnect();
	relay.inputMethodNewPopupListener_.disconnect();
	relay.inputMethodDestroyListener_.disconnect();
	relay.keyboardGrabDestroyListener_.disconnect();
	relay.keyboardGrab_ = nullptr;
	relay.inputMethod_ = nullptr;
	relay.popups_.clear();
	wlr_log(WLR_INFO, "Input method disconnected");
}

void InputMethodRelay::handleKeyboardGrabDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& relay = SignalListener::owner<InputMethodRelay>(listener);
	relay.keyboardGrabDestroyListener_.disconnect();
	relay.keyboardGrab_ = nullptr;
}

void InputMethodRelay::handleTextInputEnable(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& entry = SignalListener::owner<TextInput>(listener);
	InputMethodRelay& relay = *entry.relay;
	if (!entry.input->focused_surface ||
			entry.input->focused_surface !=
				relay.server_.seat()->keyboard_state.focused_surface) {
		return;
	}
	if (relay.activeTextInput_ == entry.input) {
		relay.sendStateToInputMethod();
		return;
	}
	relay.activeTextInput_ = entry.input;
	if (relay.inputMethod_) {
		wlr_input_method_v2_send_activate(relay.inputMethod_);
		relay.sendStateToInputMethod();
	}
	relay.server_.updateOskVisibility();
}

void InputMethodRelay::handleTextInputCommit(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& entry = SignalListener::owner<TextInput>(listener);
	InputMethodRelay& relay = *entry.relay;
	if (relay.activeTextInput_ == entry.input) {
		relay.sendStateToInputMethod();
	}
}

void InputMethodRelay::handleTextInputDisable(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& entry = SignalListener::owner<TextInput>(listener);
	InputMethodRelay& relay = *entry.relay;
	if (relay.activeTextInput_ == entry.input) {
		relay.deactivateInputMethod();
	}
}

void InputMethodRelay::handleTextInputDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& entry = SignalListener::owner<TextInput>(listener);
	InputMethodRelay& relay = *entry.relay;
	if (relay.activeTextInput_ == entry.input) {
		relay.deactivateInputMethod();
	}
	relay.removeTextInput(entry);
}

} // namespace pane
