// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputDbus.hpp"

#include "pane/KeymapBuilder.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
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
		SD_BUS_METHOD("GetVirtualKeyboard", "", "s", methodGetVirtualKeyboard,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetVirtualKeyboard", "s", "b", methodSetVirtualKeyboard,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetOskMode", "", "s", methodGetOskMode,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetOskMode", "s", "b", methodSetOskMode,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetOskVisible", "", "b", methodGetOskVisible,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetHasPhysicalKeyboard", "", "b",
			methodGetHasPhysicalKeyboard, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetKeyRemaps", "", "a{sv}", methodGetKeyRemaps,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetKeyRemaps", "a{sv}", "b", methodSetKeyRemaps,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("TapToClickChanged", "", 0),
		SD_BUS_SIGNAL("VirtualKeyboardChanged", "", 0),
		SD_BUS_SIGNAL("OskModeChanged", "", 0),
		SD_BUS_SIGNAL("OskVisibleChanged", "b", 0),
		SD_BUS_SIGNAL("HasPhysicalKeyboardChanged", "b", 0),
		SD_BUS_SIGNAL("KeyRemapsChanged", "", 0),
		SD_BUS_SIGNAL("MediaKey", "s", 0),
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

void InputDbus::emitVirtualKeyboardChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"VirtualKeyboardChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit VirtualKeyboardChanged");
	}
}

void InputDbus::emitOskModeChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"OskModeChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OskModeChanged");
	}
}

void InputDbus::emitOskVisibleChanged(bool visible) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"OskVisibleChanged", "b", visible ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OskVisibleChanged");
	}
}

void InputDbus::emitHasPhysicalKeyboardChanged(bool present) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"HasPhysicalKeyboardChanged", "b", present ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit HasPhysicalKeyboardChanged");
	}
}

void InputDbus::emitKeyRemapsChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"KeyRemapsChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit KeyRemapsChanged");
	}
}

void InputDbus::emitMediaKey(const std::string& action) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"MediaKey", "s", action.c_str()) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit MediaKey");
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

int InputDbus::methodGetVirtualKeyboard(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(message, "s",
		self.server_.virtualKeyboard().c_str());
}

int InputDbus::methodSetVirtualKeyboard(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	const char* desktopPath = nullptr;
	if (sd_bus_message_read(message, "s", &desktopPath) < 0 || !desktopPath) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected virtual keyboard desktop path");
	}
	const bool ok = self.server_.setVirtualKeyboard(desktopPath);
	return sd_bus_reply_method_return(message, "b", ok ? 1 : 0);
}

int InputDbus::methodGetOskMode(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	const std::string mode{oskModeName(self.server_.oskMode())};
	return sd_bus_reply_method_return(message, "s", mode.c_str());
}

int InputDbus::methodSetOskMode(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	const char* modeName = nullptr;
	if (sd_bus_message_read(message, "s", &modeName) < 0 || !modeName) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected OSK mode");
	}
	const auto parsed = parseOskMode(modeName);
	if (!parsed) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	self.server_.setOskMode(*parsed);
	return sd_bus_reply_method_return(message, "b", 1);
}

int InputDbus::methodGetOskVisible(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(
		message, "b", self.server_.oskVisible() ? 1 : 0);
}

int InputDbus::methodGetHasPhysicalKeyboard(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(
		message, "b", self.server_.hasPhysicalKeyboard() ? 1 : 0);
}

int InputDbus::methodGetKeyRemaps(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	sd_bus_message* raw = nullptr;
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)> reply{
		raw, &sd_bus_message_unref};
	if (sd_bus_message_open_container(
			reply.get(), SD_BUS_TYPE_ARRAY, "{sv}") < 0) {
		return -ENOMEM;
	}
	for (const auto& [from, to] : self.server_.keyRemaps()) {
		if (sd_bus_message_open_container(
				reply.get(), SD_BUS_TYPE_DICT_ENTRY, "sv") < 0 ||
				sd_bus_message_append_basic(
					reply.get(), SD_BUS_TYPE_STRING, from.c_str()) < 0 ||
				sd_bus_message_open_container(
					reply.get(), SD_BUS_TYPE_VARIANT, "s") < 0 ||
				sd_bus_message_append_basic(
					reply.get(), SD_BUS_TYPE_STRING, to.c_str()) < 0 ||
				sd_bus_message_close_container(reply.get()) < 0 ||
				sd_bus_message_close_container(reply.get()) < 0) {
			return -ENOMEM;
		}
	}
	if (sd_bus_message_close_container(reply.get()) < 0) {
		return -ENOMEM;
	}
	if (sd_bus_send(nullptr, reply.get(), nullptr) < 0) {
		return -EIO;
	}
	return 0;
}

int InputDbus::methodSetKeyRemaps(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	if (sd_bus_message_enter_container(
			message, SD_BUS_TYPE_ARRAY, "{sv}") < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a{sv} key remaps");
	}
	KeymapBuilder::RemapMap remaps;
	for (;;) {
		const int entered = sd_bus_message_enter_container(
			message, SD_BUS_TYPE_DICT_ENTRY, "sv");
		if (entered < 0) {
			return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
				"Expected a{sv} key remaps");
		}
		if (entered == 0) {
			break;
		}
		const char* from = nullptr;
		const char* to = nullptr;
		if (sd_bus_message_read(message, "s", &from) < 0 || !from ||
				sd_bus_message_read(message, "v", "s", &to) < 0 || !to ||
				sd_bus_message_exit_container(message) < 0) {
			return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
				"Expected string values in key remaps");
		}
		remaps[from] = to;
	}
	if (sd_bus_message_exit_container(message) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a{sv} key remaps");
	}
	const bool ok = self.server_.setKeyRemaps(remaps);
	return sd_bus_reply_method_return(message, "b", ok ? 1 : 0);
}

} // namespace pane
