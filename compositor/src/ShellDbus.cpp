#include "pane/ShellDbus.hpp"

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

void ShellDbus::emitToggleLauncher() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"ToggleLauncher", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit ToggleLauncher");
	}
}

} // namespace pane
