#include "pane/InputDbus.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstdint>
#include <cstring>
#include <poll.h>

namespace pane {

InputDbus::InputDbus(Server& server) noexcept : server_{server} {}

std::unique_ptr<InputDbus> InputDbus::create(Server& server) {
	auto dbus = std::unique_ptr<InputDbus>{new InputDbus{server}};
	if (!dbus->initialize()) {
		return nullptr;
	}
	return dbus;
}

bool InputDbus::initialize() {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("GetTapToClick", "", "b", methodGetTapToClick,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetTapToClick", "b", "b", methodSetTapToClick,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("TapToClickChanged", "", 0),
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
		wlr_log(WLR_ERROR, "Failed to export the input D-Bus object (%s)",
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
		WL_EVENT_READABLE, &InputDbus::handleBusIo, this);
	timerSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&InputDbus::handleBusTimer, this);
	if (!ioSource_ || !timerSource_) {
		return false;
	}
	dispatch();
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return true;
}

InputDbus::~InputDbus() {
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

void InputDbus::emitTapToClickChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"TapToClickChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit TapToClickChanged");
	}
}

void InputDbus::dispatch() {
	process();
	rearm();
}

void InputDbus::process() {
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

void InputDbus::rearm() {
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
	const std::uint64_t millis = (timeout + 999) / 1000;
	const int clamped =
		millis > static_cast<std::uint64_t>(INT32_MAX) ? INT32_MAX
		: millis == 0                                            ? 1
													 : static_cast<int>(millis);
	wl_event_source_timer_update(timerSource_, clamped);
}

int InputDbus::handleBusIo(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	static_cast<InputDbus*>(data)->dispatch();
	return 0;
}

int InputDbus::handleBusTimer(void* data) {
	static_cast<InputDbus*>(data)->dispatch();
	return 0;
}

int InputDbus::methodGetTapToClick(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(message, "b",
		self.server_.tapToClick() ? 1 : 0);
}

int InputDbus::methodSetTapToClick(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	int enabled = 0;
	if (sd_bus_message_read(message, "b", &enabled) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected tap-to-click enabled");
	}
	self.server_.setTapToClick(enabled != 0);
	return sd_bus_reply_method_return(message, "b", 1);
}

} // namespace pane
