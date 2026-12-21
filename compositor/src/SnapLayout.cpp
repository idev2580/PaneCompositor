// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SnapLayout.hpp"

#include <algorithm>
#include <cmath>

namespace pane {

SnapSide oppositeSide(SnapSide side) noexcept {
	return side == SnapSide::Left ? SnapSide::Right : SnapSide::Left;
}

SnapSpan snapSpan(int areaX, int areaWidth, SnapSide side,
		double leftFraction) noexcept {
	const int width = std::max(0, areaWidth);
	const int leftWidth = static_cast<int>(std::lround(
		width * std::clamp(leftFraction, 0.0, 1.0)));
	if (side == SnapSide::Left) return {areaX, std::max(1, leftWidth)};
	return {areaX + leftWidth, std::max(1, width - leftWidth)};
}

double splitFractionAt(int areaX, int areaWidth, double edgeX, int minLeft,
		int minRight) noexcept {
	if (areaWidth <= 0) return 0.5;
	const double low = std::max(1, minLeft);
	const double high = areaWidth - std::max(0, minRight);
	double width = edgeX - areaX;
	// Minimums that do not fit together: split the space between them.
	if (low > high) {
		width = areaWidth * std::max(1, minLeft) /
			static_cast<double>(std::max(1, minLeft) + std::max(0, minRight));
	} else {
		width = std::clamp(width, low, high);
	}
	return std::clamp(width / areaWidth, 0.0, 1.0);
}

} // namespace pane
