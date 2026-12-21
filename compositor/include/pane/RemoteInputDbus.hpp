// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>
#include <string>

struct sd_bus;
struct sd_bus_error;
struct sd_bus_message;
struct sd_bus_slot;

namespace pane {

class Server;

// Exposes org.pane.Compositor.RemoteInput at /org/pane/Compositor/RemoteInput
// so pane-portal can open libeis remote input sessions (OpenEisSession -> FD)
// and relay legacy org.freedesktop.portal.RemoteDesktop Notify* events.
class RemoteInputDbus final {
public:
	static constexpr const char* objectPath =
		"/org/pane/Compositor/RemoteInput";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.RemoteInput";

	static std::unique_ptr<RemoteInputDbus> attach(
		sd_bus* bus, Server& server);
	~RemoteInputDbus();

	RemoteInputDbus(const RemoteInputDbus&) = delete;
	RemoteInputDbus& operator=(const RemoteInputDbus&) = delete;

	void emitSessionClosed(const std::string& sessionId);

private:
	RemoteInputDbus(sd_bus* bus, Server& server) noexcept;

	static int methodOpenEisSession(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodCloseEisSession(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodNotifyPointerMotion(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyPointerMotionAbsolute(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyPointerButton(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyPointerAxis(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodNotifyPointerAxisDiscrete(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyKeyboardKeycode(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyKeyboardKeysym(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodNotifyTouchDown(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodNotifyTouchMotion(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodNotifyTouchUp(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	[[nodiscard]] bool fromPortal(sd_bus_message* message) const;
	std::string portalSender_;
	sd_bus* bus_{};
	Server& server_;
	sd_bus_slot* slot_{};
};

} // namespace pane
