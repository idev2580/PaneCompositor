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

// org.pane.Compositor.Session at /org/pane/Compositor/Session, on the
// DisplayDbus connection (like ShellDbus). Locks the session and takes
// the lock settings the settings daemon stores
// (docs/design/LockScreen.md).
class SessionDbus final {
public:
	static constexpr const char* objectPath = "/org/pane/Compositor/Session";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Session";

	static std::unique_ptr<SessionDbus> attach(sd_bus* bus, Server& server);
	~SessionDbus();

	SessionDbus(const SessionDbus&) = delete;
	SessionDbus& operator=(const SessionDbus&) = delete;

	void emitLockedChanged(bool locked);

private:
	SessionDbus(sd_bus* bus, Server& server) noexcept;

	static int methodLogout(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodLock(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetLocked(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetLockAfterScreenOff(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetIdlePolicy(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetLockAfterScreenOff(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
};

} // namespace pane
