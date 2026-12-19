#include "pane/ScreenshotDbus.hpp"

#include "pane/GrimCapture.hpp"
#include "pane/ScreenshotPath.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <pwd.h>
#include <string>
#include <system_error>
#include <unistd.h>

namespace pane {

namespace {

constexpr const char* busyError = "org.pane.Compositor.Screenshot.Busy";
constexpr const char* failedError = "org.pane.Compositor.Screenshot.Failed";

std::filesystem::path homeDirectory() {
	if (const char* home = std::getenv("HOME"); home && *home == '/') {
		return home;
	}
	if (const passwd* entry = ::getpwuid(::getuid());
		entry && entry->pw_dir && *entry->pw_dir == '/') {
		return entry->pw_dir;
	}
	return {};
}

// $XDG_CONFIG_HOME/user-dirs.dirs (XDG Base Directory: a relative
// XDG_CONFIG_HOME is invalid and ignored), or an empty string when the
// file cannot be read.
std::string readUserDirs(const std::filesystem::path& home) {
	std::filesystem::path configHome = home / ".config";
	if (const char* value = std::getenv("XDG_CONFIG_HOME");
		value && *value == '/') {
		configHome = value;
	}
	std::ifstream file{configHome / "user-dirs.dirs"};
	if (!file) {
		return {};
	}
	return std::string{std::istreambuf_iterator<char>{file},
		std::istreambuf_iterator<char>{}};
}

} // namespace

ScreenshotDbus::ScreenshotDbus(Server& server) noexcept : server_{server} {}

std::unique_ptr<ScreenshotDbus> ScreenshotDbus::attach(
	sd_bus* bus, Server& server) {
	static const sd_bus_vtable vtable[] = {
		SD_BUS_VTABLE_START(0),
		SD_BUS_METHOD("TakeFullScreen", "", "s", methodTakeFullScreen,
			SD_BUS_VTABLE_UNPRIVILEGED),
		SD_BUS_VTABLE_END,
	};
	auto dbus = std::unique_ptr<ScreenshotDbus>{new ScreenshotDbus{server}};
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

int ScreenshotDbus::methodTakeFullScreen(sd_bus_message* message,
	void* userdata, sd_bus_error* retError) {
	auto& self = *static_cast<ScreenshotDbus*>(userdata);
	if (self.capture_) {
		return sd_bus_error_setf(retError, busyError,
			"A screenshot is already being taken");
	}
	const std::filesystem::path home = homeDirectory();
	if (home.empty()) {
		return sd_bus_error_setf(retError, failedError,
			"No home directory to save the screenshot in");
	}
	const std::filesystem::path directory =
		screenshot_path::picturesDirectory(home, readUserDirs(home)) /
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
	const std::filesystem::path file =
		screenshot_path::unusedFile(directory, localTime);
	if (file.empty()) {
		return sd_bus_error_setf(retError, failedError,
			"No free screenshot file name in %s", directory.c_str());
	}
	self.capture_ = GrimCapture::start(self.server_.eventLoop(), file,
		[&self](bool saved) { self.finishCapture(saved); });
	if (!self.capture_) {
		return sd_bus_error_setf(retError, failedError,
			"Could not start grim (is it installed?)");
	}
	// Answered from finishCapture once grim exits (sd_bus_add_object_vtable:
	// a positive return without a reply leaves the reply to the callee).
	self.pendingCall_ = sd_bus_message_ref(message);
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
	if (saved && std::filesystem::is_regular_file(file, error) &&
		std::filesystem::file_size(file, error) > 0 && !error) {
		wlr_log(WLR_INFO, "Saved screenshot %s", file.c_str());
		if (call) {
			sd_bus_reply_method_return(call, "s", file.c_str());
		}
	} else {
		wlr_log(WLR_ERROR, "Screenshot %s was not saved", file.c_str());
		std::filesystem::remove(file, error);
		if (call) {
			sd_bus_reply_method_errorf(call, failedError,
				"grim did not save the screenshot");
		}
	}
	if (call) {
		sd_bus_message_unref(call);
	}
}

} // namespace pane
