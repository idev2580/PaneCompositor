// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/HiDpiScale.hpp"

#include <algorithm>
#include <cmath>

namespace pane::daemon {
namespace {

constexpr double mmPerInch = 25.4;
constexpr double hiDpiThreshold = 135.0;
constexpr double targetLogicalDpi = 110.0;
constexpr double scaleStep = 0.25;
constexpr double minScale = 1.0;
constexpr double maxScale = 4.0;

} // namespace

double HiDpiScale::dpi(
	int widthPx, int heightPx, int physWidthMm, int physHeightMm) {
	if (widthPx <= 0 || heightPx <= 0 || physWidthMm <= 0 ||
		physHeightMm <= 0) {
		return 0.0;
	}
	// Reject bogus EDID physical dimensions (e.g. aspect-ratio encoded
	// 16x9 cm or tiny stub values).
	if (physWidthMm < 50 || physHeightMm < 50) {
		return 0.0;
	}
	const double dpiX = (static_cast<double>(widthPx) * mmPerInch) /
		static_cast<double>(physWidthMm);
	const double dpiY = (static_cast<double>(heightPx) * mmPerInch) /
		static_cast<double>(physHeightMm);
	return (dpiX + dpiY) * 0.5;
}

double HiDpiScale::recommendedScale(
	int widthPx, int heightPx, int physWidthMm, int physHeightMm) {
	const double displayDpi = dpi(widthPx, heightPx, physWidthMm, physHeightMm);
	if (displayDpi < hiDpiThreshold) {
		return minScale;
	}
	const double raw = displayDpi / targetLogicalDpi;
	const double snapped = std::round(raw / scaleStep) * scaleStep;
	return std::clamp(snapped, minScale, maxScale);
}

} // namespace pane::daemon
