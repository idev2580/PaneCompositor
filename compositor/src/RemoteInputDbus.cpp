// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/RemoteInputDbus.hpp"

#include "pane/EisInputBridge.hpp"
#include "pane/EisServer.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>

namespace pane {

RemoteInputDbus::RemoteInputDbus(sd_bus* bus, Server& server) noexcept
	: bus_{bus}, server_{server} {}

std::unique_ptr<RemoteInputDbus> RemoteInputDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("OpenEisSession", "u", "sh", methodOpenEisSession,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("CloseEisSession", "s", "b", methodCloseEisSession,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyPointerMotion", "sdd", "b",
			methodNotifyPointerMotion, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyPointerMotionAbsolute", "ssdd", "b",
			methodNotifyPointerMotionAbsolute, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyPointerButton", "siu", "b",
			methodNotifyPointerButton, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyPointerAxis", "sdd", "b",
			methodNotifyPointerAxis, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyPointerAxisDiscrete", "sui", "b",
			methodNotifyPointerAxisDiscrete, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyKeyboardKeycode", "siu", "b",
			methodNotifyKeyboardKeycode, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyKeyboardKeysym", "siu", "b",
			methodNotifyKeyboardKeysym, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyTouchDown", "ssudd", "b", methodNotifyTouchDown,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyTouchMotion", "ssudd", "b",
			methodNotifyTouchMotion, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("NotifyTouchUp", "su", "b", methodNotifyTouchUp,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("SessionClosed", "s", 0),
		SD_BUS_VTABLE_END,
	};
	auto dbus =
		std::unique_ptr<RemoteInputDbus>{new RemoteInputDbus{bus, server}};
	const int busError = sd_bus_add_object_vtable(
		bus, &dbus->slot_, objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR,
			"Failed to export the remote input D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	if (EisServer* eis = server.eisServer()) {
		RemoteInputDbus* raw = dbus.get();
		eis->setSessionClosedCallback(
			[raw](const std::string& id) { raw->emitSessionClosed(id); });
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

RemoteInputDbus::~RemoteInputDbus() {
	if (EisServer* eis = server_.eisServer()) {
		eis->setSessionClosedCallback(nullptr);
	}
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

void RemoteInputDbus::emitSessionClosed(const std::string& sessionId) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "SessionClosed",
			"s", sessionId.c_str()) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit RemoteInput SessionClosed");
	}
}

bool RemoteInputDbus::fromPortal(sd_bus_message* message) const {
	const char* sender = sd_bus_message_get_sender(message);
	return sender && portalSender_ == sender;
}

int RemoteInputDbus::methodOpenEisSession(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	// Resolve the backend once per session, not on every key or pointer event.
	sd_bus_creds* creds = nullptr;
	const char* sender = sd_bus_message_get_sender(message);
	const char* owner = nullptr;
	const bool authorized = sender && sd_bus_get_name_creds(self.bus_,
		"org.freedesktop.impl.portal.desktop.pane", SD_BUS_CREDS_UNIQUE_NAME,
		&creds) >= 0 && sd_bus_creds_get_unique_name(creds, &owner) >= 0 &&
		std::strcmp(sender, owner) == 0;
	sd_bus_creds_unref(creds);
	if (!authorized) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_ACCESS_DENIED,
			"Remote input requires the Pane portal");
	}
	self.portalSender_ = sender;
	std::uint32_t devices = 0;
	if (sd_bus_message_read(message, "u", &devices) < 0) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Expected device bitmask");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_FAILED,
			"EIS server is not available");
	}
	std::string sessionId;
	const int fd = eis->openSession(devices, sessionId);
	if (fd < 0) {
		return sd_bus_error_setf(retError, SD_BUS_ERROR_FAILED,
			"Could not open an EIS session");
	}
	// sd_bus_reply_method_return duplicates `fd` when packing 'h'.
	const int rc =
		sd_bus_reply_method_return(message, "sh", sessionId.c_str(), fd);
	::close(fd);
	return rc;
}

int RemoteInputDbus::methodCloseEisSession(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	if (sd_bus_message_read(message, "s", &sessionId) < 0 || !sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Expected session id");
	}
	EisServer* eis = self.server_.eisServer();
	const bool closed = eis && eis->closeSession(sessionId);
	return sd_bus_reply_method_return(message, "b", closed ? 1 : 0);
}

int RemoteInputDbus::methodNotifyPointerMotion(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	double dx = 0.0;
	double dy = 0.0;
	if (sd_bus_message_read(message, "sdd", &sessionId, &dx, &dy) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Pointer)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().pointerMotion(dx, dy, EisInputBridge::nowMsec());
	eis->bridge().pointerFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyPointerMotionAbsolute(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	const char* output{};
	double x = 0.0;
	double y = 0.0;
	if (sd_bus_message_read(message, "ssdd", &sessionId, &output, &x, &y) < 0 ||
			!sessionId || !output) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Pointer)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().pointerMotionAbsoluteOnOutput(
		output, x, y, EisInputBridge::nowMsec());
	eis->bridge().pointerFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyPointerButton(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	std::int32_t button = 0;
	std::uint32_t state = 0;
	if (sd_bus_message_read(message, "siu", &sessionId, &button, &state) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Pointer)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().pointerButton(static_cast<std::uint32_t>(button), state != 0,
		EisInputBridge::nowMsec());
	eis->bridge().pointerFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyPointerAxis(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	double dx = 0.0;
	double dy = 0.0;
	if (sd_bus_message_read(message, "sdd", &sessionId, &dx, &dy) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Pointer)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().pointerAxis(dx, dy, 0, 0, EisInputBridge::nowMsec());
	eis->bridge().pointerFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyPointerAxisDiscrete(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	std::uint32_t axis = 0;
	std::int32_t steps = 0;
	if (sd_bus_message_read(message, "sui", &sessionId, &axis, &steps) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Pointer)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	const bool horizontal = axis == 1U;
	const double delta = static_cast<double>(steps) * 15.0;
	eis->bridge().pointerAxis(horizontal ? delta : 0.0,
		horizontal ? 0.0 : delta, horizontal ? steps * 120 : 0,
		horizontal ? 0 : steps * 120, EisInputBridge::nowMsec());
	eis->bridge().pointerFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyKeyboardKeycode(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	std::int32_t keycode = 0;
	std::uint32_t state = 0;
	if (sd_bus_message_read(message, "siu", &sessionId, &keycode, &state) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Keyboard)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().keyboardKey(static_cast<std::uint32_t>(keycode), state != 0,
		EisInputBridge::nowMsec());
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyKeyboardKeysym(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	std::int32_t keysym = 0;
	std::uint32_t state = 0;
	if (sd_bus_message_read(message, "siu", &sessionId, &keysym, &state) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Keyboard)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().keyboardKeysym(static_cast<std::uint32_t>(keysym),
		state != 0, EisInputBridge::nowMsec());
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyTouchDown(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	const char* output{};
	std::uint32_t slot = 0;
	double x = 0.0;
	double y = 0.0;
	if (sd_bus_message_read(
			message, "ssudd", &sessionId, &output, &slot, &x, &y) < 0 ||
			!sessionId || !output) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Touch)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().touchDownOnOutput(sessionId,
		output, slot, x, y, EisInputBridge::nowMsec());
	eis->bridge().touchFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyTouchMotion(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	const char* output{};
	std::uint32_t slot = 0;
	double x = 0.0;
	double y = 0.0;
	if (sd_bus_message_read(
			message, "ssudd", &sessionId, &output, &slot, &x, &y) < 0 ||
			!sessionId || !output) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Touch)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().touchMotionOnOutput(sessionId,
		output, slot, x, y, EisInputBridge::nowMsec());
	eis->bridge().touchFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

int RemoteInputDbus::methodNotifyTouchUp(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<RemoteInputDbus*>(userdata);
	if (!self.fromPortal(message)) return -EACCES;
	const char* sessionId{};
	std::uint32_t slot = 0;
	if (sd_bus_message_read(message, "su", &sessionId, &slot) < 0 ||
			!sessionId) {
		return sd_bus_error_setf(
			retError, SD_BUS_ERROR_INVALID_ARGS, "Invalid arguments");
	}
	EisServer* eis = self.server_.eisServer();
	if (!eis || !eis->hasSession(sessionId, RemoteDeviceType::Touch)) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	eis->bridge().touchUp(sessionId, slot, false, EisInputBridge::nowMsec());
	eis->bridge().touchFrame();
	return sd_bus_reply_method_return(message, "b", 1);
}

} // namespace pane
