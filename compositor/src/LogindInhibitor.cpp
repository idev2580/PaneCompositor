// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/LogindInhibitor.hpp"

#include "pane/Wlroots.hpp"

#include <systemd/sd-bus.h>

#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace pane {

bool LogindInhibitor::setHeld(bool held) {
	if (held == this->held()) {
		return true;
	}
	if (!held) {
		release();
		return true;
	}
	return acquire();
}

bool LogindInhibitor::acquire() {
	sd_bus* bus = nullptr;
	int result = sd_bus_open_system(&bus);
	if (result < 0) {
		wlr_log(WLR_ERROR, "No system bus for the %s lock (%s)", what_,
			strerror(-result));
		return false;
	}
	// The call runs on the compositor thread; logind answers at once
	// (polkit is never interactive for Inhibit), so cap a hung logind
	// at two seconds instead of sd-bus's default 25.
	sd_bus_set_method_call_timeout(bus, 2'000'000);
	sd_bus_error error = SD_BUS_ERROR_NULL;
	sd_bus_message* reply = nullptr;
	// Inhibit(in s what, in s who, in s why, in s mode, out h fd).
	result = sd_bus_call_method(bus, "org.freedesktop.login1",
		"/org/freedesktop/login1", "org.freedesktop.login1.Manager",
		"Inhibit", &error, &reply, "ssss", what_, "PaneCompositor",
		"PaneCompositor handles this event (power settings)", "block");
	if (result < 0) {
		wlr_log(WLR_ERROR, "logind refused the %s lock: %s", what_,
			error.message ? error.message : strerror(-result));
		sd_bus_error_free(&error);
		sd_bus_unref(bus);
		return false;
	}
	int fd = -1;
	result = sd_bus_message_read(reply, "h", &fd);
	if (result >= 0) {
		// The reply owns `fd` and closes it when freed, so keep a
		// duplicate. CLOEXEC keeps child processes (shell, daemon)
		// from inheriting, and so extending, the lock.
		fd_ = fcntl(fd, F_DUPFD_CLOEXEC, 3);
	}
	sd_bus_message_unref(reply);
	sd_bus_unref(bus);
	if (fd_ < 0) {
		wlr_log(WLR_ERROR, "Could not keep the %s lock descriptor", what_);
		fd_ = -1;
		return false;
	}
	wlr_log(WLR_INFO, "Holding the logind %s lock", what_);
	return true;
}

void LogindInhibitor::release() noexcept {
	if (fd_ < 0) {
		return;
	}
	close(fd_);
	fd_ = -1;
	wlr_log(WLR_INFO, "Released the logind %s lock", what_);
}

} // namespace pane
