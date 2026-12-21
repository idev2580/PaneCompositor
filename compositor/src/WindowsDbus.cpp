// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/WindowsDbus.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstring>

namespace pane {

WindowsDbus::WindowsDbus(Server& server) noexcept : server_{server} {}

std::unique_ptr<WindowsDbus> WindowsDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("CenterWindow", "ss", "b", methodCenterWindow,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<WindowsDbus>{new WindowsDbus{server}};
	const int busError = sd_bus_add_object_vtable(bus, &dbus->slot_,
		objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to export the windows D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

WindowsDbus::~WindowsDbus() {
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

int WindowsDbus::methodCenterWindow(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<WindowsDbus*>(userdata);
	const char* appId{};
	const char* title{};
	if (sd_bus_message_read(message, "ss", &appId, &title) < 0 || !appId ||
		!title) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected an app id and a title");
	}
	const bool centered = self.server_.centerWindow(appId, title);
	return sd_bus_reply_method_return(message, "b", centered ? 1 : 0);
}

} // namespace pane
