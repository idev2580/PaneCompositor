// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/WindowsDbus.hpp"

#include "pane/LauncherCapture.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

namespace pane {
namespace {

using MessagePtr =
	std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)>;

bool appendStringEntry(sd_bus_message* reply, const char* key,
	const std::string& value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "s") >= 0 &&
		sd_bus_message_append_basic(reply, 's', value.c_str()) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendIntEntry(sd_bus_message* reply, const char* key,
	std::int32_t value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "i") >= 0 &&
		sd_bus_message_append_basic(reply, 'i', &value) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendUint64Entry(sd_bus_message* reply, const char* key,
	std::uint64_t value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "t") >= 0 &&
		sd_bus_message_append_basic(reply, 't', &value) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendBoolEntry(sd_bus_message* reply, const char* key, bool value) {
	int raw = value ? 1 : 0;
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "b") >= 0 &&
		sd_bus_message_append_basic(reply, 'b', &raw) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendLauncher(sd_bus_message* reply, Server& server) {
	auto* panel = server.launcherCapture();
	if (!panel || !panel->handle()) return true;
	int x{}, y{};
	if (!wlr_scene_node_coords(&panel->tree().node, &x, &y)) return true;
	const auto& size = panel->surface().current;
	const bool active = server.seat()->keyboard_state.focused_surface == &panel->surface();
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendStringEntry(reply, "identifier", panel->handle()->identifier) &&
		appendStringEntry(reply, "app_id", "pane-shell") &&
		appendStringEntry(reply, "title", "Applications") &&
		appendIntEntry(reply, "pid", panel->pid()) &&
		appendIntEntry(reply, "x", x) && appendIntEntry(reply, "y", y) &&
		appendIntEntry(reply, "width", size.width) &&
		appendIntEntry(reply, "height", size.height) &&
		appendBoolEntry(reply, "active", active) &&
		appendBoolEntry(reply, "minimized", false) &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendViewEntry(sd_bus_message* reply, const View& view) {
	const wlr_box bounds = view.logicalBounds();
	const char* appId = view.appId();
	const char* title = view.title();
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendUint64Entry(reply, "id", view.id()) &&
		appendStringEntry(reply, "identifier", view.toplevelIdentifier()) &&
		appendStringEntry(reply, "app_id", appId ? appId : "") &&
		appendStringEntry(reply, "title", title ? title : "") &&
		appendIntEntry(
			reply, "pid", static_cast<std::int32_t>(view.clientPid())) &&
		appendIntEntry(reply, "x", bounds.x) &&
		appendIntEntry(reply, "y", bounds.y) &&
		appendIntEntry(reply, "width", bounds.width) &&
		appendIntEntry(reply, "height", bounds.height) &&
		appendStringEntry(reply, "output", view.outputName()) &&
		appendBoolEntry(reply, "active", view.active()) &&
		appendBoolEntry(reply, "minimized", view.minimized()) &&
		appendBoolEntry(reply, "maximized", view.maximizedState()) &&
		appendBoolEntry(reply, "fullscreen", view.fullscreenState()) &&
		sd_bus_message_close_container(reply) >= 0;
}

} // namespace

WindowsDbus::WindowsDbus(sd_bus* bus, Server& server) noexcept
	: bus_{bus}, server_{server} {}

std::unique_ptr<WindowsDbus> WindowsDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("ListCaptureWindows", "", "aa{sv}", methodListWindows,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("ListWindows", "", "aa{sv}", methodListWindows,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("ActivateWindow", "t", "b", methodActivateWindow,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("MoveResizeWindow", "tiiii", "b",
			methodMoveResizeWindow, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("CloseWindow", "t", "b", methodCloseWindow,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("CenterWindow", "ss", "b", methodCenterWindow,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("WindowsChanged", "", 0),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<WindowsDbus>{new WindowsDbus{bus, server}};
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

void WindowsDbus::emitWindowsChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "WindowsChanged",
			"") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit WindowsChanged");
	}
}

int WindowsDbus::methodListWindows(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<WindowsDbus*>(userdata);
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (sd_bus_message_open_container(reply.get(), 'a', "a{sv}") < 0) {
		return -ENOMEM;
	}
	if (sd_bus_message_is_method_call(message, interfaceName, "ListCaptureWindows") > 0) {
		if (self.server_.sessionLocked()) return -EACCES;
		if (!appendLauncher(reply.get(), self.server_)) return -ENOMEM;
	}
	for (const View* view : self.server_.stackedViews()) {
		if (!view || !view->mapped()) {
			continue;
		}
		if (!appendViewEntry(reply.get(), *view)) {
			return -ENOMEM;
		}
	}
	if (sd_bus_message_close_container(reply.get()) < 0) {
		return -ENOMEM;
	}
	if (sd_bus_send(nullptr, reply.get(), nullptr) < 0) {
		return -EIO;
	}
	return 1;
}

int WindowsDbus::methodActivateWindow(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<WindowsDbus*>(userdata);
	std::uint64_t id = 0;
	if (sd_bus_message_read(message, "t", &id) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a window id");
	}
	const bool activated = self.server_.activateWindow(id);
	return sd_bus_reply_method_return(message, "b", activated ? 1 : 0);
}

int WindowsDbus::methodMoveResizeWindow(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<WindowsDbus*>(userdata);
	std::uint64_t id = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int32_t width = 0;
	std::int32_t height = 0;
	if (sd_bus_message_read(message, "tiiii", &id, &x, &y, &width, &height) <
			0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected id, x, y, width, height");
	}
	const bool applied =
		self.server_.moveResizeWindow(id, x, y, width, height);
	return sd_bus_reply_method_return(message, "b", applied ? 1 : 0);
}

int WindowsDbus::methodCloseWindow(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<WindowsDbus*>(userdata);
	std::uint64_t id = 0;
	if (sd_bus_message_read(message, "t", &id) < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS,
			"Expected a window id");
	}
	const bool closed = self.server_.closeWindow(id);
	return sd_bus_reply_method_return(message, "b", closed ? 1 : 0);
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
