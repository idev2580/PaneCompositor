// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_virtual_keyboard_manager_v1;
struct wlr_virtual_pointer_manager_v1;

namespace pane {

class Server;

// Test-only protocols for checking the compositor without real input
// devices (headless backend): virtual keyboard (wtype), virtual pointer
// (wlrctl) and screencopy (grim). Created only when the compositor runs
// with PANE_TEST_INPUT=1; a normal session never offers them, because any
// client could then type into other windows or read the screen.
class TestInput final {
public:
	// Returns nullptr when PANE_TEST_INPUT is not 1.
	static std::unique_ptr<TestInput> create(Server& server);
	~TestInput();

	TestInput(const TestInput&) = delete;
	TestInput& operator=(const TestInput&) = delete;

private:
	explicit TestInput(Server& server) noexcept;
	bool initialize();

	static void handleNewKeyboard(wl_listener* listener, void* data);
	static void handleNewPointer(wl_listener* listener, void* data);

	Server& server_;
	wlr_virtual_keyboard_manager_v1* keyboards_{};
	wlr_virtual_pointer_manager_v1* pointers_{};
	SignalListener newKeyboardListener_;
	SignalListener newPointerListener_;
};

} // namespace pane
