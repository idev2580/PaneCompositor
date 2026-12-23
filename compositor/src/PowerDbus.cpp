// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PowerDbus.hpp"

#include "pane/PowerAction.hpp"
#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstdint>
#include <cstring>

namespace pane {

PowerDbus::PowerDbus(Server& server) noexcept : server_{server} {}

std::unique_ptr<PowerDbus> PowerDbus::create(Server& server) {
	auto dbus = std::unique_ptr<PowerDbus>{new PowerDbus{server}};
	if (!dbus->initialize()) {
		return nullptr;
	}
	return dbus;
}

bool PowerDbus::initialize() {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("GetPowerButtonAction", "", "s",
			methodGetPowerButtonAction, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetPowerButtonAction", "s", "b",
			methodSetPowerButtonAction, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetLidCloseAction", "", "s", methodGetLidCloseAction,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetLidCloseAction", "s", "b", methodSetLidCloseAction,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetScreenOff", "", "b", methodGetScreenOff,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetScreenOff", "b", "b", methodSetScreenOff,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetScreenOffTimeout", "", "u",
			methodGetScreenOffTimeout, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetScreenOffTimeout", "u", "b",
			methodSetScreenOffTimeout, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetAutoSuspendTimeout", "", "u",
			methodGetAutoSuspendTimeout, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetAutoSuspendTimeout", "u", "b",
			methodSetAutoSuspendTimeout, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("ScreenOffChanged", "b", 0),
		SD_BUS_VTABLE_END,
	};
	int busError = sd_bus_open_user(&bus_);
	if (busError < 0) {
		wlr_log(WLR_INFO, "No session bus available (%s), D-Bus disabled",
			strerror(-busError));
		return false;
	}
	busError = sd_bus_add_object_vtable(bus_, &slot_, objectPath,
		interfaceName, vtable, this);
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to export the power D-Bus object (%s)",
			strerror(-busError));
		return false;
	}
	busError = sd_bus_request_name(bus_, serviceName, 0);
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to own %s (%s), D-Bus disabled",
			serviceName, strerror(-busError));
		return false;
	}
	if (!watch_.start(server_.eventLoop(), bus_,
			[](const char* operation, int error) {
				wlr_log(WLR_ERROR, "%s stopped watching session bus at %s (%s)",
					interfaceName, operation, std::strerror(error));
			})) {
		return false;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return true;
}

PowerDbus::~PowerDbus() {
	watch_.stop();
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
	if (bus_) {
		sd_bus_flush(bus_);
		sd_bus_unref(bus_);
		bus_ = nullptr;
	}
}

void PowerDbus::emitScreenOffChanged(bool off) {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"ScreenOffChanged", "b", off ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit ScreenOffChanged");
	}
	watch_.rearm();
}

namespace {

int readAction(sd_bus_message* message, sd_bus_error* retError,
	PowerAction& action) {
	const char* name = nullptr;
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected an action name");
	}
	const auto parsed = parsePowerAction(name);
	if (!parsed) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Unknown power action: %s", name);
	}
	action = *parsed;
	return 1;
}

int replyAction(sd_bus_message* message, PowerAction action) {
	const std::string_view name = powerActionName(action);
	// powerActionName returns string literals, so data() is terminated.
	return sd_bus_reply_method_return(message, "s", name.data());
}

} // namespace

int PowerDbus::methodGetPowerButtonAction(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<PowerDbus*>(userdata);
	return replyAction(
		message, self.server_.powerManager().powerButtonAction());
}

int PowerDbus::methodSetPowerButtonAction(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<PowerDbus*>(userdata);
	PowerAction action{};
	if (const int result = readAction(message, retError, action);
		result < 0) {
		return result;
	}
	if (!isPowerButtonAction(action)) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"The power button does not offer this action");
	}
	// false: stored, but logind keeps the key (lock refused).
	const bool applied =
		self.server_.powerManager().setPowerButtonAction(action);
	return sd_bus_reply_method_return(message, "b", applied ? 1 : 0);
}

int PowerDbus::methodGetLidCloseAction(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<PowerDbus*>(userdata);
	return replyAction(message, self.server_.powerManager().lidCloseAction());
}

int PowerDbus::methodSetLidCloseAction(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<PowerDbus*>(userdata);
	PowerAction action{};
	if (const int result = readAction(message, retError, action);
		result < 0) {
		return result;
	}
	if (!isLidCloseAction(action)) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Closing the lid does not offer this action");
	}
	// false: stored, but logind keeps the lid switch (lock refused).
	const bool applied = self.server_.powerManager().setLidCloseAction(action);
	return sd_bus_reply_method_return(message, "b", applied ? 1 : 0);
}

int PowerDbus::methodGetScreenOff(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<PowerDbus*>(userdata);
	return sd_bus_reply_method_return(
		message, "b", self.server_.powerManager().screenOff() ? 1 : 0);
}

int PowerDbus::methodSetScreenOff(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<PowerDbus*>(userdata);
	int off = 0;
	if (sd_bus_message_read(message, "b", &off) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected screen off");
	}
	const bool done = self.server_.powerManager().setScreenOff(off != 0);
	return sd_bus_reply_method_return(message, "b", done ? 1 : 0);
}

int PowerDbus::methodGetScreenOffTimeout(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<PowerDbus*>(userdata);
	return sd_bus_reply_method_return(message, "u",
		self.server_.powerManager().screenOffTimeout());
}

int PowerDbus::methodSetScreenOffTimeout(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<PowerDbus*>(userdata);
	std::uint32_t seconds = 0;
	if (sd_bus_message_read(message, "u", &seconds) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a timeout in seconds");
	}
	self.server_.powerManager().setScreenOffTimeout(seconds);
	return sd_bus_reply_method_return(message, "b", 1);
}

int PowerDbus::methodGetAutoSuspendTimeout(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<PowerDbus*>(userdata);
	return sd_bus_reply_method_return(message, "u",
		self.server_.powerManager().autoSuspendTimeout());
}

int PowerDbus::methodSetAutoSuspendTimeout(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<PowerDbus*>(userdata);
	std::uint32_t seconds = 0;
	if (sd_bus_message_read(message, "u", &seconds) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a timeout in seconds");
	}
	self.server_.powerManager().setAutoSuspendTimeout(seconds);
	return sd_bus_reply_method_return(message, "b", 1);
}

} // namespace pane
