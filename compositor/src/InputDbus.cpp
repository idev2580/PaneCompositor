// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputDbus.hpp"

#include "pane/InputManager.hpp"
#include "pane/KeymapBuilder.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
#include <cstdint>
#include <cstring>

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
		SD_BUS_METHOD("GetTouchpadNaturalScroll", "", "b", methodGetTouchpadNaturalScroll,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetTouchpadNaturalScroll", "b", "b", methodSetTouchpadNaturalScroll,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetMouseNaturalScroll", "", "b", methodGetMouseNaturalScroll,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetMouseNaturalScroll", "b", "b", methodSetMouseNaturalScroll,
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
		SD_BUS_SIGNAL("TouchpadNaturalScrollChanged", "", 0),
		SD_BUS_SIGNAL("MouseNaturalScrollChanged", "", 0),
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

InputDbus::~InputDbus() {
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

void InputDbus::emitTapToClickChanged() {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"TapToClickChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit TapToClickChanged");
	}
	watch_.rearm();
}

void InputDbus::emitVirtualKeyboardChanged() {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"VirtualKeyboardChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit VirtualKeyboardChanged");
	}
	watch_.rearm();
}

void InputDbus::emitOskModeChanged() {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"OskModeChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OskModeChanged");
	}
	watch_.rearm();
}

void InputDbus::emitOskVisibleChanged(bool visible) {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"OskVisibleChanged", "b", visible ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OskVisibleChanged");
	}
	watch_.rearm();
}

void InputDbus::emitHasPhysicalKeyboardChanged(bool present) {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"HasPhysicalKeyboardChanged", "b", present ? 1 : 0) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit HasPhysicalKeyboardChanged");
	}
	watch_.rearm();
}

void InputDbus::emitKeyRemapsChanged() {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"KeyRemapsChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit KeyRemapsChanged");
	}
	watch_.rearm();
}

void InputDbus::emitMediaKey(const std::string& action) {
	if (!watch_.active()) return;
	if (sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"MediaKey", "s", action.c_str()) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit MediaKey");
	}
	watch_.rearm();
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

int InputDbus::methodGetTouchpadNaturalScroll(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(message, "b",
		self.server_.inputManager().touchpadNaturalScroll() ? 1 : 0);
}

int InputDbus::methodSetTouchpadNaturalScroll(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	int enabled = 0;
	if (sd_bus_message_read(message, "b", &enabled) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected touchpad natural scrolling enabled");
	}
	self.server_.inputManager().setTouchpadNaturalScroll(enabled != 0);
	if (sd_bus_emit_signal(self.bus_, objectPath, interfaceName,
			"TouchpadNaturalScrollChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit TouchpadNaturalScrollChanged");
	}
	return sd_bus_reply_method_return(message, "b", 1);
}

int InputDbus::methodGetMouseNaturalScroll(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<InputDbus*>(userdata);
	return sd_bus_reply_method_return(message, "b",
		self.server_.inputManager().mouseNaturalScroll() ? 1 : 0);
}

int InputDbus::methodSetMouseNaturalScroll(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<InputDbus*>(userdata);
	int enabled = 0;
	if (sd_bus_message_read(message, "b", &enabled) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected mouse natural scrolling enabled");
	}
	self.server_.inputManager().setMouseNaturalScroll(enabled != 0);
	if (sd_bus_emit_signal(self.bus_, objectPath, interfaceName,
			"MouseNaturalScrollChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit MouseNaturalScrollChanged");
	}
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
