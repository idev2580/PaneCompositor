// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane::daemon {

// Converts between the 0.0-1.0 brightness used on the D-Bus API and a
// device's raw min..max range (backlight max_brightness, DDC/CI VCP 0x10
// maximum). 0.0 is min, as powerdevil maps its slider onto
// [knownSafeMinBrightness, max] (screenbrightnessagent.cpp). Values are
// clamped; max <= min yields min and 0.0.
class BrightnessScale {
public:
	[[nodiscard]] static unsigned toRaw(double fraction, unsigned max, unsigned min = 0);
	[[nodiscard]] static double toFraction(unsigned raw, unsigned max, unsigned min = 0);
};

} // namespace pane::daemon
