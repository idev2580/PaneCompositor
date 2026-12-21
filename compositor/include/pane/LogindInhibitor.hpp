// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane {

// One systemd-logind inhibitor lock in "block" mode
// (org.freedesktop.login1.Manager.Inhibit on the system bus). The lock
// lasts while the returned file descriptor stays open; release() closes
// it. Used with the low-level "handle-power-key" and "handle-lid-switch"
// locks, which stop logind's own HandlePowerKey= / HandleLidSwitch=
// handling so the compositor can handle the event instead
// (systemd INHIBITOR_LOCKS.md, logind.conf(5)).
class LogindInhibitor final {
public:
	// `what` is a logind lock type, e.g. "handle-power-key".
	explicit LogindInhibitor(const char* what) noexcept : what_{what} {}
	~LogindInhibitor() { release(); }

	LogindInhibitor(const LogindInhibitor&) = delete;
	LogindInhibitor& operator=(const LogindInhibitor&) = delete;

	// Takes the lock when `held` is true, releases it otherwise. Returns
	// false when taking the lock failed (no logind, or polkit refused).
	bool setHeld(bool held);
	[[nodiscard]] bool held() const noexcept { return fd_ >= 0; }

private:
	bool acquire();
	void release() noexcept;

	const char* what_;
	int fd_{-1};
};

} // namespace pane
