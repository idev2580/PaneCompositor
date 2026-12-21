// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/LogindInhibitor.hpp"
#include "pane/PowerAction.hpp"

#include <cstdint>
#include <string_view>

struct wl_event_source;

namespace pane {

class Server;

// Power button and lid policy (requirement 14). Holds the two settings,
// the matching logind inhibitor locks, and the screen-off state.
//
// Screens are turned off for two independent reasons: the power button
// (every screen; also SetScreenOff over D-Bus) and a closed lid
// (internal panels only). An output is off while either reason covers
// it. Turning a screen off disables the wlroots output without touching
// its display settings (see Output::setScreenOff), so turning it back on
// restores the same mode, scale and transform.
//
// On a real seat the compositor acts on an event only while it holds
// the matching logind lock; without it logind would act as well, so the
// event is left to logind (as with the System action).
//
// A later action such as suspend is one new PowerAction value plus one
// case in handlePowerKey() and handleLidSwitch().
class PowerManager final {
public:
	explicit PowerManager(Server& server) noexcept;
	~PowerManager();

	PowerManager(const PowerManager&) = delete;
	PowerManager& operator=(const PowerManager&) = delete;

	[[nodiscard]] PowerAction powerButtonAction() const noexcept {
		return powerButtonAction_;
	}
	[[nodiscard]] PowerAction lidCloseAction() const noexcept {
		return lidCloseAction_;
	}
	// Store the action. Return false for an action the event does not
	// offer (nothing changes) or when the logind lock the action needs
	// could not be taken (stored; the event stays with logind until a
	// later attempt succeeds).
	bool setPowerButtonAction(PowerAction action);
	bool setLidCloseAction(PowerAction action);

	// KEY_POWER press. Returns true when the compositor consumed the key;
	// otherwise the key reaches clients as before and logind acts on it.
	bool handlePowerKey();
	// Lid switch toggle from libinput (closed = switch state on).
	void handleLidSwitch(bool closed);

	// True while every screen is off by the power button or SetScreenOff.
	// This is also what GetScreenOff / ScreenOffChanged report.
	[[nodiscard]] bool screenOff() const noexcept { return powerButtonOff_; }
	// Called for every touch, pointer and key input. While dark it turns
	// the screens back on and returns true: that event itself is not
	// delivered to applications (the caller drops it). Otherwise it
	// restarts the automatic screen-off timer and returns false.
	bool wakeOnInput();

	// Automatic screen off: turn every screen off (as setScreenOff(true))
	// after this many seconds without input; 0 disables it.
	[[nodiscard]] std::uint32_t screenOffTimeout() const noexcept {
		return screenOffTimeout_;
	}
	void setScreenOffTimeout(std::uint32_t seconds);
	// Automatic suspend: suspend the system after every screen has been off
	// for this many seconds without input; 0 disables it.
	[[nodiscard]] std::uint32_t autoSuspendTimeout() const noexcept {
		return autoSuspendTimeout_;
	}
	void setAutoSuspendTimeout(std::uint32_t seconds);
	void setIdlePowerPaused(bool paused);
	// Continuous input (touch motion/up, key and button releases, gesture
	// updates): counts as activity for the timer, never wakes or drops.
	void noteActivity();
	// The wlroots session became active (back on our VT) or inactive.
	// Commits fail while inactive, so outputs are re-synced on return.
	void sessionActiveChanged(bool active);
	// logind resumes without necessarily switching VTs.
	void resumeFromSleep();
	// Compositor teardown: releases locks and the timer; every handler
	// becomes a no-op so device destruction cannot trigger actions.
	void shutdown();
	// True while dark (modifier updates are held back meanwhile).
	[[nodiscard]] bool inputSuppressed() const noexcept {
		return powerButtonOff_;
	}
	// Turns every screen off or back on, the same as the power button's
	// ScreenOff action. Other features (e.g. the lock screen) reuse this
	// path through org.pane.Compositor.Power.SetScreenOff. The power key
	// turns screens off this way back on. Returns false when the screens
	// cannot be turned off safely (the power-key lock was refused).
	bool setScreenOff(bool off);

	// Whether an output with this connector name should be dark now.
	[[nodiscard]] bool outputShouldBeOff(std::string_view name) const noexcept;
	// Re-applies the screen-off state to every output.
	void refreshOutputs();

private:
	// True when the compositor may act on the event guarded by `lock`.
	[[nodiscard]] bool owns(const LogindInhibitor& lock) const noexcept;
	bool updatePowerKeyLock();
	bool updateLidSwitchLock();
	[[nodiscard]] bool canAutoScreenOff() const noexcept;
	void restartIdleTimer();
	void armIdleTimer(std::uint64_t millis);
	static int handleIdleTimer(void* data);
	void updateAutoSuspendTimer();
	void armSuspendTimer(std::uint64_t millis);
	static int handleAutoSuspendTimer(void* data);

	Server& server_;
	PowerAction powerButtonAction_{PowerAction::System};
	PowerAction lidCloseAction_{PowerAction::System};
	LogindInhibitor powerKeyLock_{"handle-power-key"};
	LogindInhibitor lidSwitchLock_{"handle-lid-switch"};
	bool powerButtonOff_{};
	std::uint64_t wakeRetryAt_{};
	bool lidOff_{};
	bool lidClosed_{};
	std::uint32_t screenOffTimeout_{};
	std::uint32_t autoSuspendTimeout_{};
	wl_event_source* idleTimer_{};
	wl_event_source* suspendTimer_{};
	bool idleTimerArmed_{};
	bool suspendRequested_{};
	bool idlePowerPaused_{};
	bool sessionActive_{true};
	bool shutDown_{};
	// CLOCK_MONOTONIC milliseconds of the last input.
	std::uint64_t lastActivity_{};
	// CLOCK_MONOTONIC milliseconds when screens turned off.
	std::uint64_t screenOffSince_{};
};

} // namespace pane
