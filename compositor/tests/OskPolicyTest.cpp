// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/OskPolicy.hpp"

#include <cassert>

int main() {
	using pane::OskMode;
	using pane::oskModeName;
	using pane::parseOskMode;
	using pane::shouldShowOsk;

	assert(parseOskMode("disabled") == OskMode::Disabled);
	assert(parseOskMode("auto") == OskMode::Auto);
	assert(parseOskMode("enabled") == OskMode::Enabled);
	assert(parseOskMode("pinned") == OskMode::Pinned);
	assert(!parseOskMode("bogus").has_value());
	assert(!parseOskMode("").has_value());

	assert(oskModeName(OskMode::Disabled) == "disabled");
	assert(oskModeName(OskMode::Auto) == "auto");
	assert(oskModeName(OskMode::Enabled) == "enabled");
	assert(oskModeName(OskMode::Pinned) == "pinned");

	// Disabled: never shown.
	assert(!shouldShowOsk(OskMode::Disabled, false, false));
	assert(!shouldShowOsk(OskMode::Disabled, false, true));
	assert(!shouldShowOsk(OskMode::Disabled, true, true));

	// Auto: shown only when no physical keyboard is connected and text input is active.
	assert(!shouldShowOsk(OskMode::Auto, false, false));
	assert(shouldShowOsk(OskMode::Auto, false, true));
	assert(!shouldShowOsk(OskMode::Auto, true, false));
	assert(!shouldShowOsk(OskMode::Auto, true, true));

	// Enabled: shown on text input even with a physical keyboard.
	assert(!shouldShowOsk(OskMode::Enabled, false, false));
	assert(shouldShowOsk(OskMode::Enabled, false, true));
	assert(!shouldShowOsk(OskMode::Enabled, true, false));
	assert(shouldShowOsk(OskMode::Enabled, true, true));

	// Pinned: always shown.
	assert(shouldShowOsk(OskMode::Pinned, false, false));
	assert(shouldShowOsk(OskMode::Pinned, true, false));
	assert(shouldShowOsk(OskMode::Pinned, true, true));
	return 0;
}
