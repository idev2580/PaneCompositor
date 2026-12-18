#pragma once

namespace pane::daemon {

// Converts between the 0.0-1.0 brightness used on the D-Bus API and a
// device's raw 0..max range (backlight max_brightness, DDC/CI VCP 0x10
// maximum). Values are clamped; a non-positive max yields 0.
class BrightnessScale {
public:
	[[nodiscard]] static unsigned toRaw(double fraction, unsigned max);
	[[nodiscard]] static double toFraction(unsigned raw, unsigned max);
};

} // namespace pane::daemon
