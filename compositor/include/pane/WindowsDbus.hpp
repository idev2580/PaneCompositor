// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>

struct sd_bus;
struct sd_bus_message;
struct sd_bus_error;
struct sd_bus_slot;

namespace pane {

class Server;

// Window inspection and control adapter exposing org.pane.Compositor.Windows
// at /org/pane/Compositor/Windows on DisplayDbus's session-bus connection.
class WindowsDbus final {
public:
	static constexpr const char* objectPath = "/org/pane/Compositor/Windows";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Windows";

	// Attaches the object to an already-open bus. Returns nullptr when
	// the export fails; the caller keeps running without this object.
	static std::unique_ptr<WindowsDbus> attach(
		sd_bus* bus, Server& server);
	~WindowsDbus();

	WindowsDbus(const WindowsDbus&) = delete;
	WindowsDbus& operator=(const WindowsDbus&) = delete;

	void emitWindowsChanged();

private:
	WindowsDbus(sd_bus* bus, Server& server) noexcept;

	static int methodListWindows(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodActivateWindow(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodMoveResizeWindow(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodCloseWindow(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodCenterWindow(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	sd_bus* bus_{};
	Server& server_;
	sd_bus_slot* slot_{};
};

} // namespace pane
