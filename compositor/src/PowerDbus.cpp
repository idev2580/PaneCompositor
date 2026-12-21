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
#include <poll.h>
#include <ctime>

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
	const int fd = sd_bus_get_fd(bus_);
	if (fd < 0) {
		return false;
	}
	ioSource_ = wl_event_loop_add_fd(server_.eventLoop(), fd,
		WL_EVENT_READABLE, &PowerDbus::handleBusIo, this);
	timerSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&PowerDbus::handleBusTimer, this);
	if (!ioSource_ || !timerSource_) {
		return false;
	}
	dispatch();
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return true;
}

PowerDbus::~PowerDbus() {
	if (ioSource_) {
		wl_event_source_remove(ioSource_);
		ioSource_ = nullptr;
	}
	if (timerSource_) {
		wl_event_source_remove(timerSource_);
		timerSource_ = nullptr;
	}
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
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"ScreenOffChanged", "b", off ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit ScreenOffChanged");
	}
	if (bus_) {
		// Emitted from input handlers, outside dispatch(): make sure the
		// queued message is written out.
		rearm();
	}
}

void PowerDbus::dispatch() {
	process();
	rearm();
}

void PowerDbus::process() {
	for (;;) {
		const int result = sd_bus_process(bus_, nullptr);
		if (result < 0) {
			wlr_log(WLR_ERROR, "D-Bus processing failed: %d", result);
			return;
		}
		if (result == 0) {
			return;
		}
	}
}

void PowerDbus::rearm() {
	const int events = sd_bus_get_events(bus_);
	if (events < 0) {
		return;
	}
	std::uint32_t mask{};
	if ((events & POLLIN) != 0) {
		mask |= WL_EVENT_READABLE;
	}
	if ((events & POLLOUT) != 0) {
		mask |= WL_EVENT_WRITABLE;
	}
	if ((events & (POLLHUP | POLLERR)) != 0) {
		mask |= WL_EVENT_HANGUP | WL_EVENT_ERROR;
	}
	if (mask == 0) {
		mask = WL_EVENT_READABLE;
	}
	wl_event_source_fd_update(ioSource_, mask);
	std::uint64_t timeout{};
	if (sd_bus_get_timeout(bus_, &timeout) < 0) {
		timeout = UINT64_MAX;
	}
	if (timeout == UINT64_MAX) {
		wl_event_source_timer_update(timerSource_, 0);
		return;
	}
	// sd_bus_get_timeout() returns an absolute CLOCK_MONOTONIC time in
	// microseconds; the Wayland timer wants a relative delay.
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	const std::uint64_t nowMicros =
		static_cast<std::uint64_t>(now.tv_sec) * 1'000'000U +
		static_cast<std::uint64_t>(now.tv_nsec) / 1000U;
	const std::uint64_t delay = timeout > nowMicros ? timeout - nowMicros : 0;
	const std::uint64_t millis = (delay + 999) / 1000;
	const int clamped =
		millis > static_cast<std::uint64_t>(INT32_MAX) ? INT32_MAX
		: millis == 0                                            ? 1
													 : static_cast<int>(millis);
	wl_event_source_timer_update(timerSource_, clamped);
}

int PowerDbus::handleBusIo(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	static_cast<PowerDbus*>(data)->dispatch();
	return 0;
}

int PowerDbus::handleBusTimer(void* data) {
	static_cast<PowerDbus*>(data)->dispatch();
	return 0;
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
