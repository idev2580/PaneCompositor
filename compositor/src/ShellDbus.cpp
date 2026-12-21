// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShellDbus.hpp"

#include "pane/MainColor.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstring>

namespace pane {

ShellDbus::ShellDbus(sd_bus* bus, Server& server) noexcept
	: server_{server}, bus_{bus} {}

std::unique_ptr<ShellDbus> ShellDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_SIGNAL("ToggleLauncher", "", 0),
		SD_BUS_METHOD("SetMainColor", "s", "b", methodSetMainColor,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetColorScheme", "s", "b", methodSetColorScheme,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<ShellDbus>{new ShellDbus{bus, server}};
	const int busError = sd_bus_add_object_vtable(bus, &dbus->slot_,
		objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to export the shell D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

ShellDbus::~ShellDbus() {
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

int ShellDbus::methodSetMainColor(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<ShellDbus*>(userdata);
	const char* name = nullptr;
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a main colour name");
	}
	const auto color = mainColorFromName(name);
	if (color) self.server_.setMainColor(*color);
	else wlr_log(WLR_ERROR, "SetMainColor: unknown main colour '%s'", name);
	return sd_bus_reply_method_return(message, "b", color ? 1 : 0);
}

int ShellDbus::methodSetColorScheme(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<ShellDbus*>(userdata);
	const char* name = nullptr;
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a colour scheme name");
	}
	const auto scheme = colorSchemeFromName(name);
	if (scheme) self.server_.setColorScheme(*scheme);
	else wlr_log(WLR_ERROR, "SetColorScheme: unknown colour scheme '%s'", name);
	return sd_bus_reply_method_return(message, "b", scheme ? 1 : 0);
}

void ShellDbus::emitToggleLauncher() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"ToggleLauncher", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit ToggleLauncher");
	}
}

} // namespace pane
