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

// Shell-control adapter exposing org.pane.Compositor.Shell at
// /org/pane/Compositor/Shell. It shares the DisplayDbus connection:
// one service name, one more object path. The shell subscribes to the
// signal; the settings daemon calls SetMainColor("purple"|"blue") and
// SetColorScheme("dark"|"light") with the stored colour scheme. Every
// call runs on the compositor thread.
class ShellDbus final {
public:
	static constexpr const char* objectPath = "/org/pane/Compositor/Shell";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Shell";

	// Attaches the object to an already-open bus. Returns nullptr when
	// the export fails; the caller keeps running without this object.
	static std::unique_ptr<ShellDbus> attach(sd_bus* bus, Server& server);
	~ShellDbus();

	ShellDbus(const ShellDbus&) = delete;
	ShellDbus& operator=(const ShellDbus&) = delete;

	void emitToggleLauncher();

private:
	ShellDbus(sd_bus* bus, Server& server) noexcept;
	static int methodSetMainColor(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetColorScheme(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
};

} // namespace pane
