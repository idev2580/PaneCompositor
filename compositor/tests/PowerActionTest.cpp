// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PowerAction.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
} // namespace

int main() {
	using pane::PowerAction;
	for (const PowerAction action :
		{PowerAction::System, PowerAction::ScreenOff, PowerAction::Ignore}) {
		require(pane::parsePowerAction(pane::powerActionName(action)) == action,
			"Every action must survive a name round trip");
	}
	require(pane::parsePowerAction("system") == PowerAction::System,
		"system must parse");
	require(pane::parsePowerAction("screen_off") == PowerAction::ScreenOff,
		"screen_off must parse");
	require(pane::parsePowerAction("ignore") == PowerAction::Ignore,
		"ignore must parse");
	require(!pane::parsePowerAction("suspend"),
		"suspend is not offered yet");
	require(!pane::parsePowerAction(""), "An empty name must not parse");
	require(!pane::parsePowerAction("Screen_Off"),
		"Names are case-sensitive");

	require(pane::isPowerButtonAction(PowerAction::System) &&
			pane::isPowerButtonAction(PowerAction::ScreenOff),
		"The power button offers system and screen_off");
	require(!pane::isPowerButtonAction(PowerAction::Ignore),
		"The power button does not offer ignore");
	require(pane::isLidCloseAction(PowerAction::System) &&
			pane::isLidCloseAction(PowerAction::ScreenOff) &&
			pane::isLidCloseAction(PowerAction::Ignore),
		"The lid offers system, screen_off and ignore");

	require(pane::isInternalConnector("eDP-1"), "eDP is internal");
	require(pane::isInternalConnector("LVDS-1"), "LVDS is internal");
	require(pane::isInternalConnector("DSI-1"), "DSI is internal");
	require(!pane::isInternalConnector("HDMI-A-1"), "HDMI is external");
	require(!pane::isInternalConnector("DP-2"), "DP is external");
	require(!pane::isInternalConnector("eDP"), "A bare type is no connector");
	require(!pane::isInternalConnector("WL-1"), "Nested outputs are external");
	return EXIT_SUCCESS;
}
