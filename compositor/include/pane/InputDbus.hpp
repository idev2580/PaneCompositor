// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DbusWatch.hpp"

#include <memory>
#include <string>

namespace pane {

class Server;

// Session-bus adapter exposing org.pane.Compositor.Inputs. It owns its
// own service name (one sd-bus connection owns one well-known name, and
// DisplayDbus already owns org.pane.Compositor). Like DisplayDbus, the
// bus file descriptor and timeout are driven by the Wayland event loop,
// so every method runs on the compositor thread.
class InputDbus final {
public:
	static constexpr const char* serviceName = "org.pane.Compositor.Inputs";
	static constexpr const char* objectPath = "/org/pane/Compositor/Inputs";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Inputs";

	// Returns nullptr when no session bus is available; the compositor
	// keeps running without D-Bus in that case.
	static std::unique_ptr<InputDbus> create(Server& server);
	~InputDbus();

	InputDbus(const InputDbus&) = delete;
	InputDbus& operator=(const InputDbus&) = delete;

	void emitTapToClickChanged();
	void emitVirtualKeyboardChanged();
	void emitOskModeChanged();
	void emitOskVisibleChanged(bool visible);
	void emitHasPhysicalKeyboardChanged(bool present);
	void emitKeyRemapsChanged();
	void emitMediaKey(const std::string& action);

private:
	explicit InputDbus(Server& server) noexcept;
	bool initialize();

	static int methodGetTapToClick(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetTapToClick(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetTouchpadNaturalScroll(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetTouchpadNaturalScroll(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetMouseNaturalScroll(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetMouseNaturalScroll(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetVirtualKeyboard(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetVirtualKeyboard(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetOskMode(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetOskMode(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetOskVisible(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetHasPhysicalKeyboard(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodGetKeyRemaps(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetKeyRemaps(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
	DbusWatch watch_;
};

} // namespace pane
