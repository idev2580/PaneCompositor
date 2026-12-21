// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SleepLock.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cerrno>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <poll.h>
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
	const int fd = sd_bus_get_fd(bus_);
	if (fd < 0) {
		return false;
	}
	ioSource_ = wl_event_loop_add_fd(server_.eventLoop(), fd,
		WL_EVENT_READABLE, &SleepLock::handleBusIo, this);
	timerSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&SleepLock::handleBusTimer, this);
	if (!ioSource_ || !timerSource_) {
		return false;
	}
	takeInhibitor();
	dispatch();
	return true;
}

void SleepLock::stopWatching() noexcept {
	// wl_event_source_remove is safe from inside the source's own callback.
	if (ioSource_) {
		wl_event_source_remove(ioSource_);
		ioSource_ = nullptr;
	}
	if (timerSource_) {
		wl_event_source_remove(timerSource_);
		timerSource_ = nullptr;
	}
}

SleepLock::~SleepLock() {
	releaseInhibitor();
	stopWatching();
	if (suspendSlot_) {
		sd_bus_slot_unref(suspendSlot_);
		suspendSlot_ = nullptr;
	}
	if (inhibitSlot_) {
		sd_bus_slot_unref(inhibitSlot_);
		inhibitSlot_ = nullptr;
	}
	if (signalSlot_) {
		sd_bus_slot_unref(signalSlot_);
		signalSlot_ = nullptr;
	}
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
	if (!bus_ || !ioSource_) {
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
	dispatch();
	return true;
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

void SleepLock::dispatch() {
	if (!ioSource_) {
		return;
	}
	for (;;) {
		const int result = sd_bus_process(bus_, nullptr);
		if (result < 0) {
			// The connection is gone (e.g. the system bus restarted). Stop
			// watching it, or a hung-up fd would wake the loop forever.
			wlr_log(WLR_ERROR, "System bus connection lost (%s); no longer "
				"locking before sleep", std::strerror(-result));
			stopWatching();
			// Without the signal the inhibitor would only delay every
			// suspend until logind's timeout.
			releaseInhibitor();
			preparingForSleep_ = false;
			return;
		}
		if (result == 0) {
			break;
		}
	}
	const int events = sd_bus_get_events(bus_);
	std::uint32_t mask = WL_EVENT_READABLE;
	if (events > 0 && (events & POLLOUT) != 0) {
		mask |= WL_EVENT_WRITABLE;
	}
	wl_event_source_fd_update(ioSource_, mask);
	std::uint64_t timeout{};
	if (sd_bus_get_timeout(bus_, &timeout) < 0 || timeout == UINT64_MAX) {
		wl_event_source_timer_update(timerSource_, 0);
		return;
	}
	// sd_bus_get_timeout is an absolute CLOCK_MONOTONIC time in µs.
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	const std::uint64_t nowUs = static_cast<std::uint64_t>(now.tv_sec) *
		1000000U + static_cast<std::uint64_t>(now.tv_nsec) / 1000U;
	const std::uint64_t waitMs =
		timeout > nowUs ? (timeout - nowUs + 999U) / 1000U : 1U;
	wl_event_source_timer_update(timerSource_,
		static_cast<int>(waitMs > 60000U ? 60000U : (waitMs == 0 ? 1U : waitMs)));
}

int SleepLock::handleBusIo(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	static_cast<SleepLock*>(data)->dispatch();
	return 0;
}

int SleepLock::handleBusTimer(void* data) {
	static_cast<SleepLock*>(data)->dispatch();
	return 0;
}

} // namespace pane
