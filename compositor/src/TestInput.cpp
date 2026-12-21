// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TestInput.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <cstdlib>
#include <cstring>

namespace pane {

TestInput::TestInput(Server& server) noexcept
	: server_{server},
	  newKeyboardListener_{this, &TestInput::handleNewKeyboard},
	  newPointerListener_{this, &TestInput::handleNewPointer} {}

std::unique_ptr<TestInput> TestInput::create(Server& server) {
	const char* flag = std::getenv("PANE_TEST_INPUT");
	if (!flag || std::strcmp(flag, "1") != 0) {
		return nullptr;
	}
	auto input = std::unique_ptr<TestInput>{new TestInput{server}};
	if (!input->initialize()) {
		wlr_log(WLR_ERROR, "Failed to create the test input protocols");
		return nullptr;
	}
	wlr_log(WLR_INFO, "PANE_TEST_INPUT=1: virtual keyboard, virtual "
		"pointer and screencopy are offered to every client");
	return input;
}

bool TestInput::initialize() {
	keyboards_ = wlr_virtual_keyboard_manager_v1_create(server_.display());
	pointers_ = wlr_virtual_pointer_manager_v1_create(server_.display());
	if (!keyboards_ || !pointers_) {
		return false;
	}
	newKeyboardListener_.connect(keyboards_->events.new_virtual_keyboard);
	newPointerListener_.connect(pointers_->events.new_virtual_pointer);
	return true;
}

TestInput::~TestInput() {
	newKeyboardListener_.disconnect();
	newPointerListener_.disconnect();
}

void TestInput::handleNewKeyboard(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<TestInput>(listener);
	auto* keyboard = static_cast<wlr_virtual_keyboard_v1*>(data);
	self.server_.addInputDevice(&keyboard->keyboard.base);
}

void TestInput::handleNewPointer(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<TestInput>(listener);
	auto* event = static_cast<wlr_virtual_pointer_v1_new_pointer_event*>(data);
	self.server_.addInputDevice(&event->new_pointer->pointer.base);
}

} // namespace pane
