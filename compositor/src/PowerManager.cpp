// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PowerManager.hpp"

#include "pane/Output.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <ctime>

namespace pane {

PowerManager::PowerManager(Server& server) noexcept : server_{server} {}

PowerManager::~PowerManager() {
	if (idleTimer_) {
		wl_event_source_remove(idleTimer_);
		idleTimer_ = nullptr;
	}
	if (suspendTimer_) {
		wl_event_source_remove(suspendTimer_);
		suspendTimer_ = nullptr;
	}
}

void PowerManager::setScreenOffTimeout(std::uint32_t seconds) {
	screenOffTimeout_ = seconds;
	restartIdleTimer();
}

void PowerManager::setAutoSuspendTimeout(std::uint32_t seconds) {
	autoSuspendTimeout_ = seconds;
	updateAutoSuspendTimer();
}

namespace {

std::uint64_t nowMillis() {
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<std::uint64_t>(now.tv_sec) * 1000U +
		static_cast<std::uint64_t>(now.tv_nsec) / 1'000'000U;
}

} // namespace

void PowerManager::restartIdleTimer() {
	// Full period from now; disarmed while dark, while another VT is
	// active, or with no timeout.
	lastActivity_ = nowMillis();
	if (screenOffTimeout_ == 0 || powerButtonOff_ || !sessionActive_) {
		armIdleTimer(0);
		return;
	}
	armIdleTimer(static_cast<std::uint64_t>(screenOffTimeout_) * 1000U);
}

void PowerManager::armIdleTimer(std::uint64_t millis) {
	if (!idleTimer_) {
		if (millis == 0) {
			return;
		}
		idleTimer_ = wl_event_loop_add_timer(server_.eventLoop(),
			&PowerManager::handleIdleTimer, this);
		if (!idleTimer_) {
			wlr_log(WLR_ERROR, "Could not create the screen-off timer");
			return;
		}
	}
	const std::uint64_t limit = 0x7fffffffU;
	wl_event_source_timer_update(idleTimer_,
		static_cast<int>(millis > limit ? limit : millis));
	idleTimerArmed_ = millis != 0;
}

void PowerManager::noteActivity() {
	if (shutDown_) {
		return;
	}
	// Only a timestamp: the timer, when it fires, re-arms itself for the
	// rest of the period (no timer syscall per motion event).
	lastActivity_ = nowMillis();
	if (!idleTimerArmed_ && screenOffTimeout_ != 0 && !powerButtonOff_ &&
		sessionActive_) {
		restartIdleTimer();
	}
}

int PowerManager::handleIdleTimer(void* data) {
	auto& self = *static_cast<PowerManager*>(data);
	self.idleTimerArmed_ = false;
	if (self.screenOffTimeout_ == 0 || self.powerButtonOff_ ||
		!self.sessionActive_) {
		return 0;
	}
	const std::uint64_t period =
		static_cast<std::uint64_t>(self.screenOffTimeout_) * 1000U;
	const std::uint64_t idle = nowMillis() - self.lastActivity_;
	if (idle < period) {
		self.armIdleTimer(period - idle);
		return 0;
	}
	wlr_log(WLR_INFO, "No input for %u s: turning screens off",
		self.screenOffTimeout_);
	self.setScreenOff(true);
	return 0;
}

void PowerManager::setAutoSuspendPaused(bool paused) {
	if (autoSuspendPaused_ == paused) {
		return;
	}
	autoSuspendPaused_ = paused;
	wlr_log(WLR_INFO, "Automatic suspend %s (configured delay %u s)",
		paused ? "paused" : "resumed", autoSuspendTimeout_);
	updateAutoSuspendTimer();
}

void PowerManager::updateAutoSuspendTimer() {
	if (shutDown_ || !powerButtonOff_ || autoSuspendTimeout_ == 0 ||
		!sessionActive_ || autoSuspendPaused_ || suspendRequested_) {
		armSuspendTimer(0);
		return;
	}
	const std::uint64_t period =
		static_cast<std::uint64_t>(autoSuspendTimeout_) * 1000U;
	const std::uint64_t elapsed = nowMillis() - screenOffSince_;
	if (elapsed >= period) {
		armSuspendTimer(1);
		return;
	}
	armSuspendTimer(period - elapsed);
}

void PowerManager::armSuspendTimer(std::uint64_t millis) {
	if (!suspendTimer_) {
		if (millis == 0) {
			return;
		}
		suspendTimer_ = wl_event_loop_add_timer(server_.eventLoop(),
			&PowerManager::handleAutoSuspendTimer, this);
		if (!suspendTimer_) {
			wlr_log(WLR_ERROR, "Could not create the auto-suspend timer");
			return;
		}
	}
	const std::uint64_t limit = 0x7fffffffU;
	wl_event_source_timer_update(suspendTimer_,
		static_cast<int>(millis > limit ? limit : millis));
}

int PowerManager::handleAutoSuspendTimer(void* data) {
	auto& self = *static_cast<PowerManager*>(data);
	if (self.shutDown_ || !self.powerButtonOff_ ||
		self.autoSuspendTimeout_ == 0 || !self.sessionActive_ ||
		self.autoSuspendPaused_ || self.suspendRequested_) {
		return 0;
	}
	const std::uint64_t period =
		static_cast<std::uint64_t>(self.autoSuspendTimeout_) * 1000U;
	const std::uint64_t elapsed = nowMillis() - self.screenOffSince_;
	if (elapsed < period) {
		self.armSuspendTimer(period - elapsed);
		return 0;
	}
	wlr_log(WLR_INFO, "Screen off for %u s without input: suspending system",
		self.autoSuspendTimeout_);
	self.suspendRequested_ = true;
	self.server_.suspendSystem();
	return 0;
}

void PowerManager::shutdown() {
	shutDown_ = true;
	if (idleTimer_) {
		wl_event_source_remove(idleTimer_);
		idleTimer_ = nullptr;
	}
	if (suspendTimer_) {
		wl_event_source_remove(suspendTimer_);
		suspendTimer_ = nullptr;
	}
	idleTimerArmed_ = false;
	suspendRequested_ = false;
	powerKeyLock_.setHeld(false);
	lidSwitchLock_.setHeld(false);
}

void PowerManager::sessionActiveChanged(bool active) {
	if (shutDown_) {
		return;
	}
	sessionActive_ = active;
	if (active) {
		// Commits made while away failed; bring outputs in line.
		refreshOutputs();
	}
	restartIdleTimer();
	updateAutoSuspendTimer();
}

void PowerManager::resumeFromSleep() {
	if (shutDown_) {
		return;
	}
	wlr_log(WLR_INFO, "Resuming from sleep: active=%d, screen off=%d, lid off=%d",
		sessionActive_, powerButtonOff_, lidOff_);
	// A sleeping machine may have blanked before suspend. Leave lid policy
	// and the session lock intact. Even a lit screen needs a fresh idle
	// period so a timeout due at suspend cannot blank it on return.
	if (powerButtonOff_) {
		setScreenOff(false);
	} else {
		refreshOutputs();
		restartIdleTimer();
	}
	if (sessionActive_) {
		server_.scheduleFrames();
	}
}

bool PowerManager::setPowerButtonAction(PowerAction action) {
	if (!isPowerButtonAction(action)) {
		return false;
	}
	const PowerAction previous = powerButtonAction_;
	powerButtonAction_ = action;
	const bool locked = updatePowerKeyLock();
	// Leaving ScreenOff while dark (pressed off with that action) would
	// leave no way back, so switch the screens on. A re-sent identical
	// value must not wake screens turned off through SetScreenOff.
	if (previous == PowerAction::ScreenOff &&
		action != PowerAction::ScreenOff && powerButtonOff_) {
		setScreenOff(false);
	}
	return locked;
}

bool PowerManager::setLidCloseAction(PowerAction action) {
	if (!isLidCloseAction(action)) {
		return false;
	}
	lidCloseAction_ = action;
	const bool locked = updateLidSwitchLock();
	// Picking ScreenOff with the lid already closed applies it now;
	// any other action undoes it.
	lidOff_ = action == PowerAction::ScreenOff && lidClosed_ &&
		owns(lidSwitchLock_);
	refreshOutputs();
	return locked;
}

bool PowerManager::handlePowerKey() {
	if (shutDown_) {
		return false;
	}
	if (wakeRetryAt_) {
		wakeOnInput();
		return true;
	}
	if (powerButtonOff_) {
		// Screens turned off (by this key or SetScreenOff) come back on
		// with the power key whatever the action is; setScreenOff(true)
		// took the lock for that.
		wlr_log(WLR_INFO, "Power key: turning screens on");
		setScreenOff(false);
		return true;
	}
	if (!owns(powerKeyLock_)) {
		return false;
	}
	switch (powerButtonAction_) {
	case PowerAction::System:
		return false;
	case PowerAction::ScreenOff:
		wlr_log(WLR_INFO, "Power key: turning screens off");
		setScreenOff(true);
		return true;
	case PowerAction::Ignore:
		return true;
	}
	return false;
}

void PowerManager::handleLidSwitch(bool closed) {
	if (shutDown_) {
		return;
	}
	if (closed == lidClosed_) {
		return;
	}
	lidClosed_ = closed;
	wlr_log(WLR_INFO, "Lid %s", closed ? "closed" : "opened");
	if (!closed) {
		// Opening the lid undoes what closing it did, and wakes screens
		// the idle timer turned off while it was closed.
		lidOff_ = false;
		if (powerButtonOff_) {
			setScreenOff(false);
		}
	} else if (owns(lidSwitchLock_)) {
		switch (lidCloseAction_) {
		case PowerAction::System:
		case PowerAction::Ignore:
			break;
		case PowerAction::ScreenOff:
			lidOff_ = true;
			break;
		}
	}
	refreshOutputs();
}

bool PowerManager::setScreenOff(bool off) {
	if (off == powerButtonOff_) {
		return true;
	}
	powerButtonOff_ = off;
	// While dark the power key must stay with the compositor even with
	// the System action, or logind would power off on the wake press.
	if (!updatePowerKeyLock() && off) {
		powerButtonOff_ = false;
		wlr_log(WLR_ERROR,
			"Not turning screens off: the power key would stay with logind");
		return false;
	}
	if (off) {
		screenOffSince_ = nowMillis();
		suspendRequested_ = false;
		// Contacts and grabs started before must not keep driving
		// clients while the screens are dark.
		server_.cancelTouchInput();
	} else {
		suspendRequested_ = false;
	}
	refreshOutputs();
	if (!off) {
		// Modifier changes were not sent while dark.
		server_.resendKeyboardModifiers();
	}
	restartIdleTimer();
	updateAutoSuspendTimer();
	server_.emitScreenOffChanged(off);
	server_.screenOffChanged(off);
	return true;
}

bool PowerManager::wakeOnInput() {
	if (shutDown_) {
		return false;
	}
	if (wakeRetryAt_) {
		// A broken monitor must not swallow input on the working ones.
		bool dark = true;
		for (const Output* output : server_.outputList()) {
			if (output->wlrOutput() && output->wlrOutput()->enabled) {
				dark = false;
				break;
			}
		}
		if (nowMillis() >= wakeRetryAt_) {
			wlr_log(WLR_INFO, "Retrying output wake after input");
			refreshOutputs();
		}
		noteActivity();
		return dark;
	}
	if (!powerButtonOff_) {
		noteActivity();
		return false;
	}
	wlr_log(WLR_INFO, "Input while dark: turning screens on");
	setScreenOff(false);
	return true;
}

bool PowerManager::outputShouldBeOff(std::string_view name) const noexcept {
	return powerButtonOff_ || (lidOff_ && isInternalConnector(name));
}

void PowerManager::refreshOutputs() {
	wakeRetryAt_ = 0;
	for (Output* output : server_.outputList()) {
		const bool off = outputShouldBeOff(output->name());
		if (!output->setScreenOff(off)) {
			// A failed modeset leaves the output dark even after the global
			// screen-off flag cleared. Retry on the next wake event.
			if (!off) {
				wakeRetryAt_ = nowMillis() + 500;
			}
			wlr_log(WLR_ERROR, "Output %s kept its previous power state",
				output->name());
		}
	}
}

bool PowerManager::owns(const LogindInhibitor& lock) const noexcept {
	// Only a compositor on a real seat receives the hardware keys, and
	// only there does logind act on them too.
	return !server_.hasSession() || lock.held();
}

bool PowerManager::updatePowerKeyLock() {
	if (!server_.hasSession()) {
		// Nested or headless: never take the key away from the host.
		return true;
	}
	return powerKeyLock_.setHeld(
		powerButtonAction_ != PowerAction::System || powerButtonOff_);
}

bool PowerManager::updateLidSwitchLock() {
	if (!server_.hasSession()) {
		return true;
	}
	return lidSwitchLock_.setHeld(lidCloseAction_ != PowerAction::System);
}

} // namespace pane
