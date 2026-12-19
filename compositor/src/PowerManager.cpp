#include "pane/PowerManager.hpp"

#include "pane/Output.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

PowerManager::PowerManager(Server& server) noexcept : server_{server} {}

PowerManager::~PowerManager() {
	if (idleTimer_) {
		wl_event_source_remove(idleTimer_);
		idleTimer_ = nullptr;
	}
}

void PowerManager::setScreenOffTimeout(std::uint32_t seconds) {
	screenOffTimeout_ = seconds;
	restartIdleTimer();
}

void PowerManager::restartIdleTimer() {
	if (!idleTimer_) {
		if (screenOffTimeout_ == 0) {
			return;
		}
		idleTimer_ = wl_event_loop_add_timer(server_.eventLoop(),
			&PowerManager::handleIdleTimer, this);
		if (!idleTimer_) {
			wlr_log(WLR_ERROR, "Could not create the screen-off timer");
			return;
		}
	}
	// 0 disarms; while dark there is nothing to time.
	const std::uint32_t maxSeconds = 0x7fffffffU / 1000U;
	const std::uint32_t seconds =
		screenOffTimeout_ > maxSeconds ? maxSeconds : screenOffTimeout_;
	wl_event_source_timer_update(idleTimer_,
		powerButtonOff_ ? 0 : static_cast<int>(seconds * 1000U));
}

int PowerManager::handleIdleTimer(void* data) {
	auto& self = *static_cast<PowerManager*>(data);
	wlr_log(WLR_INFO, "No input for %u s: turning screens off",
		self.screenOffTimeout_);
	self.setScreenOff(true);
	return 0;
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
	if (closed == lidClosed_) {
		return;
	}
	lidClosed_ = closed;
	wlr_log(WLR_INFO, "Lid %s", closed ? "closed" : "opened");
	if (!closed) {
		// Opening the lid undoes what closing it did.
		lidOff_ = false;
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
		// Contacts and grabs started before must not keep driving
		// clients while the screens are dark.
		server_.cancelTouchInput();
	}
	refreshOutputs();
	if (!off) {
		// Modifier changes were not sent while dark.
		server_.resendKeyboardModifiers();
	}
	restartIdleTimer();
	server_.emitScreenOffChanged(off);
	return true;
}

bool PowerManager::wakeOnInput() {
	if (!powerButtonOff_) {
		restartIdleTimer();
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
	for (Output* output : server_.outputList()) {
		if (!output->setScreenOff(outputShouldBeOff(output->name()))) {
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
