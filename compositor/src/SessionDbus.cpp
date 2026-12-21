// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SessionDbus.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstdint>
#include <cstring>

namespace pane {

SessionDbus::SessionDbus(sd_bus* bus, Server& server) noexcept
	: server_{server}, bus_{bus} {}

std::unique_ptr<SessionDbus> SessionDbus::attach(sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("Logout", "", "", methodLogout, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("Lock", "", "b", methodLock, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetLocked", "", "b", methodGetLocked,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetLockAfterScreenOff", "", "bu",
			methodGetLockAfterScreenOff, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetIdlePolicy", "bub", "b", methodSetIdlePolicy,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetLockAfterScreenOff", "bu", "b",
			methodSetLockAfterScreenOff, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("LockedChanged", "b", 0),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<SessionDbus>{new SessionDbus{bus, server}};
	const int busError = sd_bus_add_object_vtable(bus, &dbus->slot_,
		objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to export the session D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

SessionDbus::~SessionDbus() {
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

void SessionDbus::emitLockedChanged(bool locked) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "LockedChanged",
			"b", locked ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit LockedChanged");
	}
}

int SessionDbus::methodLogout(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<SessionDbus*>(userdata);
	sd_bus_creds* credentials = nullptr;
	pid_t pid = 0;
	if (sd_bus_query_sender_creds(message, SD_BUS_CREDS_PID, &credentials) >= 0) {
		sd_bus_creds_get_pid(credentials, &pid);
		sd_bus_creds_unref(credentials);
	}
	if (!self.server_.isShellProcess(pid) || self.server_.sessionLocked()) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_ACCESS_DENIED,
			"Logout requires the Pane shell and an unlocked session");
	}
	// SDDM's helper shares our logind scope. Exit the Wayland loop and
	// let the display manager close the session after teardown.
	wlr_log(WLR_INFO, "Pane shell requested logout");
	const int result = sd_bus_reply_method_return(message, "");
	self.server_.terminate();
	return result;
}

int SessionDbus::methodLock(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SessionDbus*>(userdata);
	self.server_.lockSession();
	return sd_bus_reply_method_return(message, "b",
		self.server_.sessionLocked() ? 1 : 0);
}

int SessionDbus::methodGetLocked(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SessionDbus*>(userdata);
	return sd_bus_reply_method_return(message, "b",
		self.server_.sessionLocked() ? 1 : 0);
}

int SessionDbus::methodGetLockAfterScreenOff(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SessionDbus*>(userdata);
	bool enabled = false;
	std::uint32_t delay = 0;
	self.server_.lockAfterScreenOff(enabled, delay);
	return sd_bus_reply_method_return(message, "bu", enabled ? 1 : 0, delay);
}

int SessionDbus::methodSetIdlePolicy(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<SessionDbus*>(userdata);
	int enabled = 0;
	std::uint32_t delay = 0;
	int paused = 0;
	if (sd_bus_message_read(message, "bub", &enabled, &delay, &paused) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected lock enabled, delay seconds and pause state");
	}
	// Only a temporary pause inhibits screen off and suspend. The saved
	// auto-lock preference controls locking independently.
	self.server_.powerManager().setIdlePowerPaused(paused != 0);
	self.server_.setLockAfterScreenOff(enabled && !paused, delay);
	return sd_bus_reply_method_return(message, "b", 1);
}

int SessionDbus::methodSetLockAfterScreenOff(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<SessionDbus*>(userdata);
	int enabled = 0;
	std::uint32_t delay = 0;
	if (sd_bus_message_read(message, "bu", &enabled, &delay) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected (enabled, delay seconds)");
	}
	self.server_.setLockAfterScreenOff(enabled != 0, delay);
	return sd_bus_reply_method_return(message, "b", 1);
}

} // namespace pane
