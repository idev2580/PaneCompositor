// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/RemoteInputPolicy.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>

extern "C" {
#include <wlr/types/wlr_keyboard.h>
}

struct xkb_keymap;

namespace pane {

class Keyboard;
class Server;
class Touch;

// Injects emulated pointer, keyboard, and touch events into PaneCompositor's
// seat and cursor pipeline (used by both libeis and legacy RemoteDesktop D-Bus
// Notify* methods).
class EisInputBridge final {
public:
	explicit EisInputBridge(Server& server);
	~EisInputBridge();

	EisInputBridge(const EisInputBridge&) = delete;
	EisInputBridge& operator=(const EisInputBridge&) = delete;

	[[nodiscard]] bool initialize();
	[[nodiscard]] xkb_keymap* keymap() const noexcept;
	void currentModifiers(std::uint32_t& depressed, std::uint32_t& latched,
		std::uint32_t& locked, std::uint32_t& group) const noexcept;

	void pointerMotion(double dx, double dy, std::uint32_t timeMsec);
	void pointerMotionAbsolute(double lx, double ly, std::uint32_t timeMsec);
	void pointerMotionAbsoluteOnOutput(std::string_view outputName, double x,
		double y, std::uint32_t timeMsec);
	void pointerButton(std::uint32_t button, bool pressed,
		std::uint32_t timeMsec);
	void pointerAxis(double dx, double dy, std::int32_t discreteX,
		std::int32_t discreteY, std::uint32_t timeMsec);
	void pointerFrame();

	void keyboardKey(std::uint32_t keycode, bool pressed,
		std::uint32_t timeMsec);
	void keyboardKeysym(std::uint32_t keysym, bool pressed,
		std::uint32_t timeMsec);

	void touchDown(std::string_view session, std::uint32_t clientTouchId, double lx, double ly,
		std::uint32_t timeMsec);
	void touchDownOnOutput(std::string_view session, std::string_view outputName,
		std::uint32_t clientTouchId, double x, double y,
		std::uint32_t timeMsec);
	void touchMotion(std::string_view session, std::uint32_t clientTouchId, double lx, double ly,
		std::uint32_t timeMsec);
	void touchMotionOnOutput(std::string_view session, std::string_view outputName,
		std::uint32_t clientTouchId, double x, double y,
		std::uint32_t timeMsec);
	void touchUp(std::string_view session, std::uint32_t clientTouchId, bool cancel,
		std::uint32_t timeMsec);
	void touchFrame();
	void cancelTouches(std::string_view session);
	void cancelAllTouches();

	[[nodiscard]] static std::uint32_t nowMsec() noexcept;

private:
	bool outputCoordsToLayout(std::string_view outputName, double x, double y,
		double& lx, double& ly) const noexcept;

	Server& server_;
	wlr_keyboard keyboard_{};
	bool keyboardInitialized_{};
	std::unique_ptr<Keyboard> keyboardHandler_;
	bool loggedKeyboardInput_{};
	std::map<std::string, std::unique_ptr<Touch>, std::less<>> touchDevices_;
};

} // namespace pane
