#pragma once

#include "pane/LogindInhibitor.hpp"
#include "pane/PowerAction.hpp"

namespace pane {

class Server;

// Power button and lid policy (requirement 14). Holds the two settings,
// the matching logind inhibitor locks, and the screen-off state.
//
// Screens are turned off for two independent reasons: the power button
// (every screen, toggled by each press) and a closed lid (internal panels
// only). An output is off while either reason covers it. Turning a screen
// off disables the wlroots output without touching its display settings
// (see Output::setScreenOff), so turning it back on restores the same
// mode, scale and transform.
//
// A later action such as suspend is one new PowerAction value plus one
// case in handlePowerKey() and handleLidSwitch().
class PowerManager final {
public:
	explicit PowerManager(Server& server) noexcept;

	PowerManager(const PowerManager&) = delete;
	PowerManager& operator=(const PowerManager&) = delete;

	[[nodiscard]] PowerAction powerButtonAction() const noexcept {
		return powerButtonAction_;
	}
	[[nodiscard]] PowerAction lidCloseAction() const noexcept {
		return lidCloseAction_;
	}
	// Return false for an action the event does not offer.
	bool setPowerButtonAction(PowerAction action);
	bool setLidCloseAction(PowerAction action);

	// KEY_POWER press. Returns true when the compositor consumed the key;
	// with the System action it returns false and the key reaches
	// clients as before (logind acts on it independently).
	bool handlePowerKey();
	// Lid switch toggle from libinput (closed = switch state on).
	void handleLidSwitch(bool closed);

	// True while the power button turned the screens off. Touch, pointer
	// and key input (other than the power key) is dropped meanwhile so
	// touches on a dark screen do not reach applications.
	[[nodiscard]] bool inputSuppressed() const noexcept {
		return powerButtonOff_;
	}
	// True while any output is turned off by this class.
	[[nodiscard]] bool screenOff() const noexcept {
		return powerButtonOff_ || lidOff_;
	}
	// Turns every screen off or back on, the same as the power button's
	// ScreenOff action. Other features (e.g. the lock screen) can reuse
	// this path through org.pane.Compositor.Power.SetScreenOff.
	void setScreenOff(bool off);

	// Re-applies the screen-off state to every output. Called when an
	// output appears so a monitor plugged in while dark stays dark.
	void refreshOutputs();

private:
	void updateLocks();
	void applyScreenState(bool wasOff);

	Server& server_;
	PowerAction powerButtonAction_{PowerAction::System};
	PowerAction lidCloseAction_{PowerAction::System};
	LogindInhibitor powerKeyLock_{"handle-power-key"};
	LogindInhibitor lidSwitchLock_{"handle-lid-switch"};
	bool powerButtonOff_{};
	bool lidOff_{};
	bool lidClosed_{};
};

} // namespace pane
