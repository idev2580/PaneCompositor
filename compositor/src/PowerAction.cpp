// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PowerAction.hpp"

#include <array>

namespace pane {

std::optional<PowerAction> parsePowerAction(std::string_view name) noexcept {
	if (name == "system") {
		return PowerAction::System;
	}
	if (name == "screen_off") {
		return PowerAction::ScreenOff;
	}
	if (name == "ignore") {
		return PowerAction::Ignore;
	}
	return std::nullopt;
}

std::string_view powerActionName(PowerAction action) noexcept {
	switch (action) {
	case PowerAction::System:
		return "system";
	case PowerAction::ScreenOff:
		return "screen_off";
	case PowerAction::Ignore:
		return "ignore";
	}
	return "system";
}

bool isPowerButtonAction(PowerAction action) noexcept {
	return action == PowerAction::System || action == PowerAction::ScreenOff;
}

bool isLidCloseAction(PowerAction action) noexcept {
	return action == PowerAction::System ||
		action == PowerAction::ScreenOff || action == PowerAction::Ignore;
}

bool isInternalConnector(std::string_view name) noexcept {
	const std::size_t dash = name.find('-');
	if (dash == std::string_view::npos) {
		return false;
	}
	const std::string_view type = name.substr(0, dash);
	constexpr std::array<std::string_view, 3> internalTypes{
		"eDP", "LVDS", "DSI"};
	for (const std::string_view internal : internalTypes) {
		if (type == internal) {
			return true;
		}
	}
	return false;
}

} // namespace pane
