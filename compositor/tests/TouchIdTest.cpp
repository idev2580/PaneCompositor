// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchId.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
}

int main() {
	require(pane::formatTouchId("ELAN Touchscreen", true, 0x04f3, 0x2a5c,
				"ELAN0001:00", "pci-0000:00:15.0-platform-i2c") ==
			"touch:ELAN Touchscreen|04f3:2a5c|ELAN0001:00|pci-0000:00:15.0-platform-i2c",
		"Full info must format all segments");
	require(pane::formatTouchId("ELAN Touchscreen", true, 0x04f3, 0x2a5c,
				nullptr, "pci-0000:00:15.0") ==
			"touch:ELAN Touchscreen|04f3:2a5c||pci-0000:00:15.0",
		"A missing serial must leave an empty segment");
	require(pane::formatTouchId("Virtual Touch", false, 0, 0, nullptr, nullptr) ==
			"touch:Virtual Touch|||",
		"A non-libinput device must fall back to the name alone");
	require(pane::formatTouchId(nullptr, false, 0, 0, nullptr, nullptr) ==
			"touch:|||",
		"A null name must not crash");
	// touchIdFor() itself needs live libinput hardware and stays untested;
	// headless CI has no touch devices.
	std::cout << "Touch ID checks passed\n";
	return EXIT_SUCCESS;
}
