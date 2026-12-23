// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SleepLock.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace pane {
namespace {

constexpr const char* loginService = "org.freedesktop.login1";
constexpr const char* loginPath = "/org/freedesktop/login1";
constexpr const char* loginManager = "org.freedesktop.login1.Manager";

} // namespace

SleepLock::SleepLock(Server& server) noexcept : server_{server} {}

std::unique_ptr<SleepLock> SleepLock::create(Server& server) {
	auto lock = std::unique_ptr<SleepLock>{new SleepLock{server}};
	return lock->initialize() ? std::move(lock) : nullptr;
}

bool SleepLock::initialize() {
	int result = sd_bus_open_system(&bus_);
	if (result < 0) {
		wlr_log(WLR_INFO, "No system bus (%s); not locking before sleep",
			std::strerror(-result));
		return false;
	}
	result = sd_bus_match_signal(bus_, &signalSlot_, loginService, loginPath,
		loginManager, "PrepareForSleep", &SleepLock::handlePrepareForSleep,
		this);
	if (result < 0) {
		wlr_log(WLR_ERROR, "Cannot watch PrepareForSleep (%s)",
			std::strerror(-result));
		return false;
	}
	takeInhibitor();
	return watch_.start(server_.eventLoop(), bus_,
		[this](const char* operation, int error) {
			wlr_log(WLR_ERROR, "SleepLock stopped watching system bus at %s (%s)",
				operation, std::strerror(error));
			disconnect();
		});
}

void SleepLock::disconnect() noexcept {
	watch_.stop();
	releaseInhibitor();
	preparingForSleep_ = false;
	suspendSlot_ = sd_bus_slot_unref(suspendSlot_);
	inhibitSlot_ = sd_bus_slot_unref(inhibitSlot_);
	signalSlot_ = sd_bus_slot_unref(signalSlot_);
}

SleepLock::~SleepLock() {
	disconnect();
	if (bus_) {
		sd_bus_flush_close_unref(bus_);
		bus_ = nullptr;
	}
}

void SleepLock::takeInhibitor() {
	if (inhibitorFd_ >= 0 || inhibitSlot_) {
		return;
	}
	const int result = sd_bus_call_method_async(bus_, &inhibitSlot_,
		loginService, loginPath, loginManager, "Inhibit",
		&SleepLock::handleInhibitReply, this, "ssss", "sleep",
		"PaneCompositor", "Lock the screen before sleeping", "delay");
	if (result < 0) {
		wlr_log(WLR_ERROR, "Cannot ask logind for a sleep inhibitor (%s)",
			std::strerror(-result));
	}
}

void SleepLock::releaseInhibitor() noexcept {
	if (inhibitorFd_ >= 0) {
		::close(inhibitorFd_);
		inhibitorFd_ = -1;
	}
}

void SleepLock::lockShown() {
	if (preparingForSleep_ && inhibitorFd_ >= 0) {
		wlr_log(WLR_INFO, "Lock shown; letting the system sleep");
		releaseInhibitor();
	}
}

bool SleepLock::suspend() {
	if (!bus_ || !watch_.active()) {
		wlr_log(WLR_ERROR, "Cannot suspend: system bus unavailable");
		return false;
	}
	if (suspendSlot_) {
		return true;
	}
	// interactive=false: unattended auto-suspend must not block waiting for a
	// polkit prompt while screens are dark (org.freedesktop.login1(5)).
	const int result = sd_bus_call_method_async(bus_, &suspendSlot_,
		loginService, loginPath, loginManager, "Suspend",
		&SleepLock::handleSuspendReply, this, "b", 0);
	if (result < 0) {
		wlr_log(WLR_ERROR, "Cannot ask logind to suspend (%s)",
			std::strerror(-result));
		return false;
	}
	return watch_.rearm();
}

int SleepLock::handleSuspendReply(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SleepLock*>(userdata);
	sd_bus_slot_unref(self.suspendSlot_);
	self.suspendSlot_ = nullptr;
	if (sd_bus_message_is_method_error(message, nullptr)) {
		const sd_bus_error* error = sd_bus_message_get_error(message);
		wlr_log(WLR_ERROR, "logind refused suspend: %s",
			error && error->message ? error->message : "unknown error");
	}
	return 0;
}

int SleepLock::handleInhibitReply(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SleepLock*>(userdata);
	sd_bus_slot_unref(self.inhibitSlot_);
	self.inhibitSlot_ = nullptr;
	if (sd_bus_message_is_method_error(message, nullptr)) {
		const sd_bus_error* error = sd_bus_message_get_error(message);
		wlr_log(WLR_ERROR, "logind refused the sleep inhibitor: %s",
			error && error->message ? error->message : "unknown error");
		return 0;
	}
	int fd = -1;
	if (sd_bus_message_read(message, "h", &fd) < 0 || fd < 0) {
		wlr_log(WLR_ERROR, "Malformed logind Inhibit reply");
		return 0;
	}
	// The descriptor belongs to the message (sd_bus_message_read_basic(3)).
	self.inhibitorFd_ = ::fcntl(fd, F_DUPFD_CLOEXEC, 3);
	if (self.inhibitorFd_ < 0) {
		wlr_log(WLR_ERROR, "Cannot keep the sleep inhibitor: %s",
			std::strerror(errno));
	}
	return 0;
}

int SleepLock::handlePrepareForSleep(sd_bus_message* message, void* userdata,
	sd_bus_error* retError) {
	static_cast<void>(retError);
	auto& self = *static_cast<SleepLock*>(userdata);
	int start = 0;
	if (sd_bus_message_read(message, "b", &start) < 0) {
		return 0;
	}
	self.preparingForSleep_ = start != 0;
	if (self.preparingForSleep_) {
		wlr_log(WLR_INFO, "System is going to sleep; locking");
		self.server_.lockSession();
		if (self.server_.lockShown()) {
			self.releaseInhibitor();
		}
	} else {
		self.takeInhibitor();
		self.server_.powerManager().resumeFromSleep();
	}
	return 0;
}

} // namespace pane
