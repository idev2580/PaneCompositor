#include "pane/daemon/BrightnessScale.hpp"

#include <algorithm>
#include <cmath>

namespace pane::daemon {

unsigned BrightnessScale::toRaw(double fraction, unsigned max) {
	if (max == 0 || std::isnan(fraction)) {
		return 0;
	}
	const double clamped = std::clamp(fraction, 0.0, 1.0);
	return static_cast<unsigned>(std::lround(clamped * static_cast<double>(max)));
}

double BrightnessScale::toFraction(unsigned raw, unsigned max) {
	if (max == 0) {
		return 0.0;
	}
	return std::clamp(
		static_cast<double>(raw) / static_cast<double>(max), 0.0, 1.0);
}

} // namespace pane::daemon
