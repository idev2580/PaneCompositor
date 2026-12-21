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

// Window-control adapter exposing org.pane.Compositor.Windows at
// /org/pane/Compositor/Windows. It shares the DisplayDbus connection:
// one service name, one more object path. Every method runs on the
// compositor thread and may call wlroots directly.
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

private:
	explicit WindowsDbus(Server& server) noexcept;

	static int methodCenterWindow(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	Server& server_;
	sd_bus_slot* slot_{};
};

} // namespace pane
