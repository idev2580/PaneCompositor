// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DbusWatch.hpp"

#include <memory>

namespace pane {

class Server;

// Locks the session before the system suspends (docs/design/LockScreen.md
// 7, answer 6). Holds a logind "sleep" delay inhibitor; on
// PrepareForSleep(true) it locks and releases the inhibitor once the lock
// covers every output, so the screen shows the lock, not the desktop, on
// resume. On PrepareForSleep(false) it takes a new inhibitor.
// See org.freedesktop.login1(5): Inhibit(), PrepareForSleep.
class SleepLock final {
public:
	// Returns nullptr without a system bus; the compositor runs on.
	static std::unique_ptr<SleepLock> create(Server& server);
	~SleepLock();

	SleepLock(const SleepLock&) = delete;
	SleepLock& operator=(const SleepLock&) = delete;

	// Called once the lock is shown on every output.
	void lockShown();
	// Asynchronously asks systemd-logind to suspend the system
	// (org.freedesktop.login1.Manager.Suspend(false)).
	bool suspend();

private:
	explicit SleepLock(Server& server) noexcept;
	bool initialize();
	void takeInhibitor();
	void releaseInhibitor() noexcept;
	void disconnect() noexcept;

	static int handlePrepareForSleep(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int handleInhibitReply(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int handleSuspendReply(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* signalSlot_{};
	sd_bus_slot* inhibitSlot_{};
	sd_bus_slot* suspendSlot_{};
	DbusWatch watch_;
	int inhibitorFd_{-1};
	bool preparingForSleep_{false};
};

} // namespace pane
