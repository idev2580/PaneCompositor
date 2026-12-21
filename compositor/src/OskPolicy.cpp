// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/OskPolicy.hpp"

namespace pane {

std::optional<OskMode> parseOskMode(std::string_view value) noexcept {
	if (value == "disabled") {
		return OskMode::Disabled;
	}
	if (value == "auto") {
		return OskMode::Auto;
	}
	if (value == "enabled") {
		return OskMode::Enabled;
	}
	if (value == "pinned") {
		return OskMode::Pinned;
	}
	return std::nullopt;
}

std::string_view oskModeName(OskMode mode) noexcept {
	switch (mode) {
	case OskMode::Disabled:
		return "disabled";
	case OskMode::Auto:
		return "auto";
	case OskMode::Enabled:
		return "enabled";
	case OskMode::Pinned:
		return "pinned";
	}
	return "auto";
}

bool shouldShowOsk(OskMode mode, bool hasPhysicalKeyboard,
	bool textInputActive) noexcept {
	switch (mode) {
	case OskMode::Disabled:
		return false;
	case OskMode::Auto:
		return !hasPhysicalKeyboard && textInputActive;
	case OskMode::Enabled:
		return textInputActive;
	case OskMode::Pinned:
		return true;
	}
	return false;
}

} // namespace pane
