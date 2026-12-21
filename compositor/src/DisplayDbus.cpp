// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DisplayDbus.hpp"

#include "pane/DisplayConfig.hpp"
#include "pane/DisplayConfigWire.hpp"
#include "pane/Output.hpp"
#include "pane/RemoteInputDbus.hpp"
#include "pane/Server.hpp"
#include "pane/ScreenshotDbus.hpp"
#include "pane/SessionDbus.hpp"
#include "pane/ShellDbus.hpp"
#include "pane/ShortcutDbus.hpp"
#include "pane/WindowsDbus.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <poll.h>
#include <string>
#include <utility>
#include <vector>

namespace pane {
namespace {

constexpr const char* errorUnknownOutput =
	"org.pane.Compositor.Display.UnknownOutput";

using MessagePtr =
	std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)>;

int failUnknownOutput(sd_bus_error* retError, const char* name) {
	return sd_bus_error_setf(retError, errorUnknownOutput,
		"Unknown output '%s'", name);
}

int failInvalidArgs(sd_bus_error* retError, const char* detail) {
	return sd_bus_error_setf(retError, SD_BUS_ERROR_INVALID_ARGS, "%s",
		detail);
}

bool appendStringArray(sd_bus_message* reply,
	const std::vector<std::string>& values) {
	if (sd_bus_message_open_container(reply, 'a', "s") < 0) {
		return false;
	}
	for (const auto& value : values) {
		if (sd_bus_message_append_basic(reply, 's', value.c_str()) < 0) {
			return false;
		}
	}
	return sd_bus_message_close_container(reply) >= 0;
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

bool appendUintEntry(sd_bus_message* reply, const char* key,
	std::uint32_t value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "u") >= 0 &&
		sd_bus_message_append_basic(reply, 'u', &value) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendDoubleEntry(sd_bus_message* reply, const char* key, double value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "d") >= 0 &&
		sd_bus_message_append_basic(reply, 'd', &value) >= 0 &&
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

bool appendStringEntry(sd_bus_message* reply, const char* key,
	const std::string& value) {
	return sd_bus_message_open_container(reply, 'e', "sv") >= 0 &&
		sd_bus_message_append_basic(reply, 's', key) >= 0 &&
		sd_bus_message_open_container(reply, 'v', "s") >= 0 &&
		sd_bus_message_append_basic(reply, 's', value.c_str()) >= 0 &&
		sd_bus_message_close_container(reply) >= 0 &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendInfo(sd_bus_message* reply, const DisplayInfo& info) {
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendStringEntry(reply, "name", info.name) &&
		appendStringEntry(reply, "description", info.description) &&
		appendStringEntry(reply, "make", info.make) &&
		appendStringEntry(reply, "model", info.model) &&
		appendStringEntry(reply, "serial", info.serial) &&
		appendIntEntry(reply, "logical_width", info.logicalWidth) &&
		appendIntEntry(reply, "logical_height", info.logicalHeight) &&
		appendIntEntry(reply, "width", info.width) &&
		appendIntEntry(reply, "height", info.height) &&
		appendIntEntry(reply, "phys_width", info.physWidth) &&
		appendIntEntry(reply, "phys_height", info.physHeight) &&
		appendIntEntry(reply, "refresh", info.refresh) &&
		appendDoubleEntry(reply, "scale", info.scale) &&
		appendUintEntry(reply, "transform", info.transform) &&
		appendIntEntry(reply, "x", info.x) &&
		appendIntEntry(reply, "y", info.y) &&
		appendBoolEntry(reply, "enabled", info.enabled) &&
		appendBoolEntry(reply, "primary", info.primary) &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendTouchDevice(
	sd_bus_message* reply, const TouchDeviceInfo& device) {
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendStringEntry(reply, "name", device.name) &&
		appendStringEntry(reply, "id", device.id) &&
		sd_bus_message_close_container(reply) >= 0;
}

bool appendMode(sd_bus_message* reply, const DisplayMode& mode) {
	return sd_bus_message_open_container(reply, 'a', "{sv}") >= 0 &&
		appendIntEntry(reply, "width", mode.width) &&
		appendIntEntry(reply, "height", mode.height) &&
		appendIntEntry(reply, "refresh", mode.refresh) &&
		appendBoolEntry(reply, "preferred", mode.preferred) &&
		appendBoolEntry(reply, "current", mode.current) &&
		sd_bus_message_close_container(reply) >= 0;
}

} // namespace

DisplayDbus::DisplayDbus(Server& server) noexcept : server_{server} {}

std::unique_ptr<DisplayDbus> DisplayDbus::create(Server& server) {
	auto dbus = std::unique_ptr<DisplayDbus>{new DisplayDbus{server}};
	if (!dbus->initialize()) {
		return nullptr;
	}
	return dbus;
}

bool DisplayDbus::initialize() {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("GetOutputs", "", "as", methodGetOutputs,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetOutput", "s", "a{sv}", methodGetOutput,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetModes", "s", "aa{sv}", methodGetModes,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("ApplyOutput", "sa{sv}", "b", methodApplyOutput,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetPrimary", "s", "b", methodSetPrimary,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetPrimary", "", "s", methodGetPrimary,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetTouchDevices", "", "aa{sv}",
			methodGetTouchDevices, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetOutputTouch", "s", "as", methodGetOutputTouch,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetOutputTouch", "sas", "b", methodSetOutputTouch,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("GetXwaylandScaleApps", "", "b",
			methodGetXwaylandScaleApps, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_METHOD("SetXwaylandScaleApps", "b", "b",
			methodSetXwaylandScaleApps, SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_SIGNAL("OutputsChanged", "", 0),
		SD_BUS_SIGNAL("OutputChanged", "s", 0),
		SD_BUS_SIGNAL("TouchDevicesChanged", "", 0),
		SD_BUS_SIGNAL("XwaylandScaleAppsChanged", "", 0),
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
		wlr_log(WLR_ERROR, "Failed to export the display D-Bus object (%s)",
			strerror(-busError));
		return false;
	}
	shellDbus_ = ShellDbus::attach(bus_, server_);
	if (!shellDbus_) {
		return false;
	}
	windowsDbus_ = WindowsDbus::attach(bus_, server_);
	if (!windowsDbus_) {
		return false;
	}
	shortcutDbus_ = ShortcutDbus::attach(bus_, server_);
	if (!shortcutDbus_) {
		return false;
	}
	screenshotDbus_ = ScreenshotDbus::attach(
		bus_, server_, [this] { rearm(); });
	if (!screenshotDbus_) {
		return false;
	}
	sessionDbus_ = SessionDbus::attach(bus_, server_);
	if (!sessionDbus_) {
		return false;
	}
	remoteInputDbus_ = RemoteInputDbus::attach(bus_, server_);
	if (!remoteInputDbus_) {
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
		WL_EVENT_READABLE, &DisplayDbus::handleBusIo, this);
	timerSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&DisplayDbus::handleBusTimer, this);
	if (!ioSource_ || !timerSource_) {
		return false;
	}
	dispatch();
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return true;
}

DisplayDbus::~DisplayDbus() {
	// Drops the capture peer tracker while the bus is still open.
	shortcutDbus_.reset();
	remoteInputDbus_.reset();
	// Answers a screenshot call still waiting while the bus is open.
	screenshotDbus_.reset();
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

void DisplayDbus::emitOutputsChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "OutputsChanged",
			"") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OutputsChanged");
	}
}

void DisplayDbus::emitOutputChanged(const std::string& name) {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName, "OutputChanged",
			"s", name.c_str()) < 0) {
		wlr_log(WLR_ERROR, "Failed to emit OutputChanged");
	}
}

void DisplayDbus::emitTouchDevicesChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"TouchDevicesChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit TouchDevicesChanged");
	}
}

void DisplayDbus::emitXwaylandScaleAppsChanged() {
	if (bus_ &&
		sd_bus_emit_signal(bus_, objectPath, interfaceName,
			"XwaylandScaleAppsChanged", "") < 0) {
		wlr_log(WLR_ERROR, "Failed to emit XwaylandScaleAppsChanged");
	}
}

void DisplayDbus::emitToggleLauncher() {
	if (shellDbus_) {
		shellDbus_->emitToggleLauncher();
	}
}

void DisplayDbus::takeScreenshot() {
	if (screenshotDbus_) screenshotDbus_->takeScreenshot();
}

void DisplayDbus::emitShortcutCaptured(const std::string& key) {
	if (shortcutDbus_) {
		shortcutDbus_->emitCaptured(key);
	}
}

void DisplayDbus::emitShortcutsChanged() {
	if (shortcutDbus_) {
		shortcutDbus_->emitShortcutsChanged();
	}
}

void DisplayDbus::emitLockedChanged(bool locked) {
	if (sessionDbus_) {
		sessionDbus_->emitLockedChanged(locked);
	}
}

void DisplayDbus::emitWindowsChanged() {
	if (windowsDbus_) {
		windowsDbus_->emitWindowsChanged();
	}
}

void DisplayDbus::dispatch() {
	process();
	rearm();
}

void DisplayDbus::process() {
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

void DisplayDbus::rearm() {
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

int DisplayDbus::handleBusIo(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	static_cast<DisplayDbus*>(data)->dispatch();
	return 0;
}

int DisplayDbus::handleBusTimer(void* data) {
	static_cast<DisplayDbus*>(data)->dispatch();
	return 0;
}

int DisplayDbus::methodGetOutputs(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<DisplayDbus*>(userdata);
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (!appendStringArray(reply.get(), self.server_.outputNames())) {
		return -ENOMEM;
	}
	if (sd_bus_send(nullptr, reply.get(), nullptr) < 0) {
		return -EIO;
	}
	return 1;
}

int DisplayDbus::methodGetOutput(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	const Output* output = self.server_.findOutput(name);
	if (!output) {
		return failUnknownOutput(retError, name);
	}
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	const bool primary = self.server_.primaryOutputName() == name;
	if (!appendInfo(reply.get(), output->info(primary))) {
		return -ENOMEM;
	}
	if (sd_bus_send(nullptr, reply.get(), nullptr) < 0) {
		return -EIO;
	}
	return 1;
}

int DisplayDbus::methodGetModes(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	const Output* output = self.server_.findOutput(name);
	if (!output) {
		return failUnknownOutput(retError, name);
	}
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (sd_bus_message_open_container(reply.get(), 'a', "a{sv}") < 0) {
		return -ENOMEM;
	}
	for (const auto& mode : output->modes()) {
		if (!appendMode(reply.get(), mode)) {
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

int DisplayDbus::methodApplyOutput(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	DisplayConfig config;
	std::vector<std::string> ignoredKeys;
	const char* detail{};
	if (parseDisplayConfig(message, config, ignoredKeys, detail) != 0) {
		return failInvalidArgs(retError, detail ? detail : "Invalid config");
	}
	for (const auto& key : ignoredKeys) {
		wlr_log(WLR_INFO, "ApplyOutput %s: ignoring unknown config key '%s'",
			name, key.c_str());
	}
	if (!self.server_.findOutput(name)) {
		return failUnknownOutput(retError, name);
	}
	const bool applied = self.server_.applyOutput(name, config);
	return sd_bus_reply_method_return(message, "b", applied ? 1 : 0);
}

int DisplayDbus::methodSetPrimary(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	if (!self.server_.setPrimaryOutput(name)) {
		return failUnknownOutput(retError, name);
	}
	return sd_bus_reply_method_return(message, "b", 1);
}

int DisplayDbus::methodGetPrimary(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<DisplayDbus*>(userdata);
	return sd_bus_reply_method_return(message, "s",
		self.server_.primaryOutputName().c_str());
}

int DisplayDbus::methodGetXwaylandScaleApps(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<DisplayDbus*>(userdata);
	return sd_bus_reply_method_return(message, "b",
		self.server_.xwaylandScaleApps() ? 1 : 0);
}

int DisplayDbus::methodSetXwaylandScaleApps(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	int scaleApps = 0;
	if (sd_bus_message_read(message, "b", &scaleApps) < 0) {
		return failInvalidArgs(retError, "Expected a boolean");
	}
	self.server_.setXwaylandScaleApps(scaleApps != 0);
	return sd_bus_reply_method_return(message, "b", 1);
}

int DisplayDbus::methodGetTouchDevices(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<DisplayDbus*>(userdata);
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (sd_bus_message_open_container(reply.get(), 'a', "a{sv}") < 0) {
		return -ENOMEM;
	}
	for (const auto& device : self.server_.touchDevices()) {
		if (!appendTouchDevice(reply.get(), device)) {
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

int DisplayDbus::methodGetOutputTouch(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	if (!self.server_.findOutput(name)) {
		return failUnknownOutput(retError, name);
	}
	MessagePtr reply{nullptr, &sd_bus_message_unref};
	sd_bus_message* raw{};
	if (sd_bus_message_new_method_return(message, &raw) < 0) {
		return -ENOMEM;
	}
	reply.reset(raw);
	if (!appendStringArray(reply.get(), self.server_.outputTouch(name))) {
		return -ENOMEM;
	}
	if (sd_bus_send(nullptr, reply.get(), nullptr) < 0) {
		return -EIO;
	}
	return 0;
}

int DisplayDbus::methodSetOutputTouch(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	auto& self = *static_cast<DisplayDbus*>(userdata);
	const char* name{};
	if (sd_bus_message_read(message, "s", &name) < 0 || !name) {
		return failInvalidArgs(retError, "Expected an output name");
	}
	if (sd_bus_message_enter_container(message, 'a', "s") < 0) {
		return failInvalidArgs(retError, "Expected a touch device list");
	}
	std::vector<std::string> touches;
	for (;;) {
		const char* touch{};
		const int result = sd_bus_message_read(message, "s", &touch);
		if (result < 0) {
			return failInvalidArgs(retError, "Expected touch device names");
		}
		if (result == 0) {
			break;
		}
		touches.emplace_back(touch ? touch : "");
	}
	if (sd_bus_message_exit_container(message) < 0) {
		return failInvalidArgs(retError, "Expected a touch device list");
	}
	if (!self.server_.findOutput(name)) {
		return failUnknownOutput(retError, name);
	}
	const std::vector<TouchDeviceInfo> known = self.server_.touchDevices();
	for (const auto& touch : touches) {
		const bool found = std::any_of(known.begin(), known.end(),
			[&touch](const TouchDeviceInfo& device) {
				return device.id == touch;
			});
		if (!found) {
			return failInvalidArgs(retError, "Unknown touch device");
		}
	}
	self.server_.setOutputTouch(name, std::move(touches));
	self.emitOutputChanged(name);
	return sd_bus_reply_method_return(message, "b", 1);
}

} // namespace pane
