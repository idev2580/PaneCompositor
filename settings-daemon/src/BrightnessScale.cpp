// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BrightnessScale.hpp"

#include <algorithm>
#include <cmath>

namespace pane::daemon {

unsigned BrightnessScale::toRaw(double fraction, unsigned max, unsigned min) {
	if (max <= min || std::isnan(fraction)) {
		return min;
	}
	const double clamped = std::clamp(fraction, 0.0, 1.0);
	return min + static_cast<unsigned>(std::lround(clamped * static_cast<double>(max - min)));
}

double BrightnessScale::toFraction(unsigned raw, unsigned max, unsigned min) {
	if (max <= min || raw <= min) {
		return 0.0;
	}
	return std::clamp(
		static_cast<double>(raw - min) / static_cast<double>(max - min), 0.0, 1.0);
}

} // namespace pane::daemon
