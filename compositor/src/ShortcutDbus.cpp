// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShortcutDbus.hpp"

#include "pane/Server.hpp"
#include "pane/Shortcuts.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
#include <cstring>
#include <vector>

namespace pane {
namespace {

using MessagePtr =
	std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)>;

int failInvalidArgs(sd_bus_error* retError, const char* detail) {
	return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS, "%s",
		detail);
}

bool appendStrings(sd_bus_message* reply,
	const std::vector<std::string>& values) {
	if (sd_bus_message_open_container(reply, 'a', "s") < 0) {
		return false;
	}
	for (const std::string& value : values) {
		if (sd_bus_message_append_basic(reply, 's', value.c_str()) < 0) {
			return false;
		}
	}
	return sd_bus_message_close_container(reply) >= 0;
}

bool appendStringEntry(sd_bus_message* reply, const char* key,
	const std::string& value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "s") >= 0 &&
		sd_bus_message_append_basic(reply, 's', value.c_str()) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendStringsEntry(sd_bus_message* reply, const char* key,
	const std::vector<std::string>& values) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "as") >= 0 &&
		appendStrings(reply, values) &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

// One action as a{sv}: id (s), label (s), default_keys (as), keys (as).
bool appendEntry(sd_bus_message* reply, const ShortcutTable::Entry& entry) {
	std::vector<std::string> keys;
	keys.reserve(entry.keys.size());
	for (const ShortcutKey& key : entry.keys) {
		keys.push_back(key.toString());
	}
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendStringEntry(reply, "id", entry.action.id) &&
		appendStringEntry(reply, "label", entry.action.label) &&
		appendStringsEntry(reply, "default_keys", entry.action.defaultKeys) &&
		appendStringsEntry(reply, "keys", keys) &&
		sd_bus_message_close_container(reply) >= 0;
}

// Reads one "as" at the read position.
bool readStrings(sd_bus_message* message, std::vector<std::string>& out) {
	if (sd_bus_message_enter_container(message, 'a', "s") < 0) {
		return false;
	}
	for (;;) {
		const char* value{};
		const int result = sd_bus_message_read(message, "s", &value);
		if (result < 0) {
			return false;
		}
		if (result == 0) {
			break;
		}
		out.emplace_back(value ? value : "");
	}
	return sd_bus_message_exit_container(message) >= 0;
}

} // namespace

ShortcutDbus::ShortcutDbus(sd_bus* bus, Server& server) noexcept
	: server_{server}, bus_{bus} {}

std::unique_ptr<ShortcutDbus> ShortcutDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("ListActions", "", "aa{sv}", methodListActions,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetOverrides", "a{sas}", "b", methodSetOverrides,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("StartCapture", "", "b", methodStartCapture,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("CancelCapture", "", "", methodCancelCapture,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("Captured", "s", 0),
		SD_BUS_SIGNAL("ShortcutsChanged", "", 0),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<ShortcutDbus>{new ShortcutDbus{bus, server}};
	const int busError = sd_bus_add_object_vtable(bus, &dbus->slot_,
		objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR, "Failed to export the shortcut D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

ShortcutDbus::~ShortcutDbus() {
	releaseTrack();
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

void ShortcutDbus::releaseTrack() {
	sd_bus_track* track = captureCaller_;
	captureCaller_ = nullptr;
	sd_bus_track_unref(track);
}

void ShortcutDbus::emitCaptured(const std::string& key) {
	releaseTrack();
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "Captured", "s",
			key.c_str()) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit Captured");
	}
}

void ShortcutDbus::emitShortcutsChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"ShortcutsChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit ShortcutsChanged");
	}
}

int ShortcutDbus::methodListActions(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<ShortcutDbus*>(userdata);
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (sd_bus_message_open_container(reply.get(), 'a', "a{sv}") < 0) {
		return -ENOMEM;
	}
	for (const ShortcutTable::Entry& entry :
		self.server_.shortcuts().table().entries()) {
		if (!appendEntry(reply.get(), entry)) {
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

int ShortcutDbus::methodSetOverrides(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<ShortcutDbus*>(userdata);
	if (sd_bus_message_enter_container(message, 'a', "{sas}") < 0) {
		return failInvalidArgs(retError, "Expected a{sas} overrides");
	}
	ShortcutTable::Overrides overrides;
	for (;;) {
		const int entered =
			sd_bus_message_enter_container(message, 'e', "sas");
		if (entered < 0) {
			return failInvalidArgs(retError, "Expected a{sas} overrides");
		}
		if (entered == 0) {
			break;
		}
		const char* id{};
		std::vector<std::string> keys;
		if (sd_bus_message_read(message, "s", &id) < 0 || !id ||
			!readStrings(message, keys) ||
			sd_bus_message_exit_container(message) < 0) {
			return failInvalidArgs(retError, "Expected a{sas} overrides");
		}
		overrides[id] = std::move(keys);
	}
	if (sd_bus_message_exit_container(message) < 0) {
		return failInvalidArgs(retError, "Expected a{sas} overrides");
	}
	std::string detail;
	const ShortcutTable::Result result =
		self.server_.shortcuts().setOverrides(overrides, &detail);
	if (result != ShortcutTable::Result::ok) {
		wlr_log(WLR_INFO, "Rejected shortcut overrides: %s", detail.c_str());
		// The error message carries the reason to the daemon's log.
		return failInvalidArgs(retError, detail.c_str());
	}
	return sd_bus_reply_method_return(message, "b", 1);
}

int ShortcutDbus::methodStartCapture(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<ShortcutDbus*>(userdata);
	if (self.server_.shortcuts().capturing()) {
		return sd_bus_reply_method_return(message, "b", 0);
	}
	// Watch the caller before the capture starts, so a failure here never
	// leaves a capture without a watcher.
	sd_bus_track* track{};
	if (sd_bus_track_new(self.bus_, &track, &ShortcutDbus::handleCallerGone,
			&self) < 0 ||
		sd_bus_track_add_sender(track, message) < 0) {
		sd_bus_track_unref(track);
		return sd_bus_reply_method_return(message, "b", 0);
	}
	if (!self.server_.shortcuts().startCapture()) {
		sd_bus_track_unref(track);
		return sd_bus_reply_method_return(message, "b", 0);
	}
	self.releaseTrack();
	self.captureCaller_ = track;
	return sd_bus_reply_method_return(message, "b", 1);
}

int ShortcutDbus::methodCancelCapture(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<ShortcutDbus*>(userdata);
	self.server_.shortcuts().cancelCapture();
	return sd_bus_reply_method_return(message, "");
}

int ShortcutDbus::handleCallerGone(sd_bus_track* track, void* userdata) {
	static_cast<void>(track);
	auto& self = *static_cast<ShortcutDbus*>(userdata);
	wlr_log(WLR_INFO, "Shortcut capture caller left the bus");
	self.server_.shortcuts().cancelCapture();
	// cancelCapture released the track through emitCaptured when a capture
	// was running; release it here too in case it was not.
	self.releaseTrack();
	// A positive result keeps sd-bus from queueing the empty track again.
	return 1;
}

} // namespace pane
