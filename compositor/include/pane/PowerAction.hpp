// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <optional>
#include <string_view>

namespace pane {

// What the compositor does when the power button is pressed or the
// laptop lid is closed. Both settings share this one list so a later
// action (for example suspend) is added once and offered to both.
// D-Bus and the settings file carry the string names below.
enum class PowerAction {
	// Leave the event to systemd-logind (its HandlePowerKey= /
	// HandleLidSwitch= setting). The compositor holds no inhibitor lock.
	System,
	// Power button: turn every screen off, the next press turns them on.
	// Lid: turn screens off while the lid is closed, on when it opens.
	ScreenOff,
	// Do nothing. The compositor still holds the inhibitor lock so logind
	// does nothing either.
	Ignore,
};

[[nodiscard]] std::optional<PowerAction> parsePowerAction(
	std::string_view name) noexcept;
[[nodiscard]] std::string_view powerActionName(PowerAction action) noexcept;
// The actions the settings offer for each event.
[[nodiscard]] bool isPowerButtonAction(PowerAction action) noexcept;
[[nodiscard]] bool isLidCloseAction(PowerAction action) noexcept;
// Internal panels (eDP, LVDS, DSI connectors) are the ones a closed lid
// covers. Connector names are "<type>-<index>".
[[nodiscard]] bool isInternalConnector(std::string_view name) noexcept;

} // namespace pane
