// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <memory>

struct wl_event_source;

namespace pane {

class Server;

// "Lock when the screen turns off" (docs/design/LockScreen.md 7, answers 4
// and 9): when every screen goes off, the session locks after a delay in
// seconds (0 locks at once). If the screen comes back on first, nothing
// happens. The setting is stored by the settings daemon and applied here
// over org.pane.Compositor.Session.
class ScreenOffLock final {
public:
	static std::unique_ptr<ScreenOffLock> create(Server& server);
	~ScreenOffLock();

	ScreenOffLock(const ScreenOffLock&) = delete;
	ScreenOffLock& operator=(const ScreenOffLock&) = delete;

	void configure(bool enabled, std::uint32_t delaySeconds);
	[[nodiscard]] bool enabled() const noexcept { return enabled_; }
	[[nodiscard]] std::uint32_t delaySeconds() const noexcept {
		return delaySeconds_;
	}
	// Called whenever all screens were switched off or back on (power
	// button, automatic screen off, org.pane.Compositor.Power.SetScreenOff).
	void screenOffChanged(bool off);

private:
	explicit ScreenOffLock(Server& server) noexcept;
	bool initialize();
	// Starts, restarts or stops the timer for the current state.
	void arm();
	static int handleTimer(void* data);

	Server& server_;
	wl_event_source* timer_{};
	bool enabled_{true};
	std::uint32_t delaySeconds_{0};
	bool screenOff_{false};
	std::uint64_t offSinceMillis_{0};
};

} // namespace pane
