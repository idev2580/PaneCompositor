#include "pane/PowerManager.hpp"

#include "pane/Output.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

PowerManager::PowerManager(Server& server) noexcept : server_{server} {}

bool PowerManager::setPowerButtonAction(PowerAction action) {
	if (!isPowerButtonAction(action)) {
		return false;
	}
	powerButtonAction_ = action;
	updateLocks();
	// Leaving ScreenOff while dark would leave no way to turn the
	// screens back on, so switch them on.
	if (action != PowerAction::ScreenOff && powerButtonOff_) {
		setScreenOff(false);
	}
	return true;
}

bool PowerManager::setLidCloseAction(PowerAction action) {
	if (!isLidCloseAction(action)) {
		return false;
	}
	lidCloseAction_ = action;
	updateLocks();
	const bool wasOff = screenOff();
	if (action == PowerAction::ScreenOff) {
		// Picking ScreenOff with the lid already closed applies it now.
		lidOff_ = lidClosed_;
	} else {
		lidOff_ = false;
	}
	applyScreenState(wasOff);
	return true;
}

bool PowerManager::handlePowerKey() {
	if (powerButtonOff_) {
		// Screens turned off through SetScreenOff come back on with the
		// power key whatever the action is.
		wlr_log(WLR_INFO, "Power key: turning screens on");
		setScreenOff(false);
		return true;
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
	const bool wasOff = screenOff();
	if (!closed) {
		// Opening the lid undoes what closing it did.
		lidOff_ = false;
	} else {
		switch (lidCloseAction_) {
		case PowerAction::System:
		case PowerAction::Ignore:
			break;
		case PowerAction::ScreenOff:
			lidOff_ = true;
			break;
		}
	}
	applyScreenState(wasOff);
}

void PowerManager::setScreenOff(bool off) {
	if (off == powerButtonOff_) {
		return;
	}
	const bool wasOff = screenOff();
	powerButtonOff_ = off;
	applyScreenState(wasOff);
}

void PowerManager::refreshOutputs() {
	for (Output* output : server_.outputList()) {
		const bool internal = isInternalConnector(output->name());
		output->setScreenOff(powerButtonOff_ || (lidOff_ && internal));
	}
}

void PowerManager::applyScreenState(bool wasOff) {
	refreshOutputs();
	if (wasOff != screenOff()) {
		server_.emitScreenOffChanged(screenOff());
	}
}

void PowerManager::updateLocks() {
	// Only a compositor on a real seat receives the hardware keys; a
	// nested or headless one must not take them away from the host.
	if (!server_.hasSession()) {
		return;
	}
	powerKeyLock_.setHeld(powerButtonAction_ != PowerAction::System);
	lidSwitchLock_.setHeld(lidCloseAction_ != PowerAction::System);
}

} // namespace pane
