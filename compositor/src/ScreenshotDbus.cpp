// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ScreenshotDbus.hpp"

#include "pane/GrimCapture.hpp"
#include "pane/ScreenshotPath.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstring>
#include <ctime>
#include <system_error>

namespace pane {

namespace {

constexpr const char* busyError = "org.pane.Compositor.Screenshot.Busy";
constexpr const char* failedError = "org.pane.Compositor.Screenshot.Failed";

} // namespace

ScreenshotDbus::ScreenshotDbus(
	Server& server, std::function<void()> replied) noexcept
	: server_{server}, replied_{std::move(replied)} {}

std::unique_ptr<ScreenshotDbus> ScreenshotDbus::attach(
	sd_bus* bus, Server& server, std::function<void()> replied) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("TakeFullScreen", "", "s", methodTakeFullScreen,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<ScreenshotDbus>{
		new ScreenshotDbus{server, std::move(replied)}};
	const int busError = sd_bus_add_object_vtable(bus, &dbus->slot_,
		objectPath, interfaceName, vtable, dbus.get());
	if (busError < 0) {
		wlr_log(WLR_ERROR,
			"Failed to export the screenshot D-Bus object (%s)",
			strerror(-busError));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Exported %s on the session bus", interfaceName);
	return dbus;
}

ScreenshotDbus::~ScreenshotDbus() {
	// Kills a grim still running before its call is answered.
	capture_.reset();
	if (pendingCall_) {
		std::error_code ignored;
		std::filesystem::remove(pendingFile_, ignored);
		sd_bus_reply_method_errorf(pendingCall_, failedError,
			"The compositor is shutting down");
		sd_bus_message_unref(pendingCall_);
		pendingCall_ = nullptr;
	}
	if (slot_) {
		sd_bus_slot_unref(slot_);
		slot_ = nullptr;
	}
}

void ScreenshotDbus::takeScreenshot() {
	sd_bus_error error = SD_BUS_ERROR_NULL;
	if (methodTakeFullScreen(nullptr, this, &error) < 0) {
		wlr_log(WLR_ERROR, "Screenshot failed: %s", error.message ? error.message : "unknown error");
	}
	sd_bus_error_free(&error);
}

int ScreenshotDbus::methodTakeFullScreen(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<ScreenshotDbus*>(userdata);
	if (self.server_.sessionLocked()) return sd_bus_error_setf(retError, failedError, "Session locked");
	if (self.capture_) {
		return sd_bus_error_setf(retError, busyError,
			"A screenshot is already being taken");
	}
	const std::filesystem::path home = screenshot_path::homeDirectory();
	if (home.empty()) {
		return sd_bus_error_setf(retError, failedError,
			"No home directory to save the screenshot in");
	}
	const std::filesystem::path directory =
		screenshot_path::picturesDirectory(
			home, screenshot_path::readUserDirs(home)) /
		"Screenshots";
	std::error_code error;
	std::filesystem::create_directories(directory, error);
	if (error) {
		return sd_bus_error_setf(retError, failedError,
			"Cannot create %s: %s", directory.c_str(),
			error.message().c_str());
	}
	const std::time_t now = std::time(nullptr);
	std::tm localTime{};
	if (!::localtime_r(&now, &localTime)) {
		return sd_bus_error_setf(retError, failedError,
			"Cannot read the local time");
	}
	// The file is created empty here so the name stays ours; grim then
	// writes into it.
	const std::filesystem::path file =
		screenshot_path::reserveFile(directory, localTime, error);
	if (file.empty()) {
		return sd_bus_error_setf(retError, failedError,
			"Cannot create a screenshot file in %s: %s", directory.c_str(),
			error.message().c_str());
	}
	self.capture_ = GrimCapture::start(self.server_.eventLoop(),
		self.server_.screencopyAccess(), file,
		[&self](bool saved) { self.finishCapture(saved); });
	if (!self.capture_) {
		std::filesystem::remove(file, error);
		return sd_bus_error_setf(retError, failedError,
			"Could not start grim (is it installed?)");
	}
	// Answered from finishCapture once grim exits (sd_bus_add_object_vtable:
	// a positive return without a reply leaves the reply to the callee).
	self.pendingCall_ = message ? sd_bus_message_ref(message) : nullptr;
	self.pendingFile_ = file;
	return 1;
}

void ScreenshotDbus::finishCapture(bool saved) {
	// Runs inside the capture's own exit handler, which no longer touches
	// the capture after calling here.
	capture_.reset();
	sd_bus_message* call = pendingCall_;
	pendingCall_ = nullptr;
	const std::filesystem::path file = std::move(pendingFile_);
	pendingFile_.clear();
	std::error_code error;
	const bool written = saved &&
		std::filesystem::is_regular_file(file, error) && !error &&
		std::filesystem::file_size(file, error) > 0 && !error;
	int replyResult = 0;
	if (written) {
		wlr_log(WLR_INFO, "Saved screenshot %s", file.c_str());
		if (call) {
			// A path that is not valid UTF-8 cannot go in a D-Bus string;
			// the failure reply below then answers instead.
			replyResult = sd_bus_reply_method_return(call, "s", file.c_str());
		}
	} else {
		wlr_log(WLR_ERROR, "Screenshot %s was not saved", file.c_str());
		// The file is the one reserved for this capture.
		std::filesystem::remove(file, error);
	}
	if (call && (!written || replyResult < 0)) {
		if (replyResult < 0) {
			wlr_log(WLR_ERROR, "Failed to reply with %s: %s", file.c_str(),
				strerror(-replyResult));
		}
		replyResult = sd_bus_reply_method_errorf(call, failedError,
			written ? "The screenshot was saved but its path cannot be sent"
					: "grim did not save the screenshot (see the "
					  "compositor log)");
		if (replyResult < 0) {
			wlr_log(WLR_ERROR, "Failed to send the screenshot error: %s",
				strerror(-replyResult));
		}
	}
	if (call) {
		sd_bus_message_unref(call);
	}
	if (replied_) {
		replied_();
	}
}

} // namespace pane
