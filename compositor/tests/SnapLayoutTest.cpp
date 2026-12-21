// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SnapLayout.hpp"

#include <cmath>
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
	using pane::SnapSide;
	using pane::snapSpan;
	using pane::splitFractionAt;

	const auto left = snapSpan(0, 1280, SnapSide::Left, 0.5);
	const auto right = snapSpan(0, 1280, SnapSide::Right, 0.5);
	require(left.x == 0 && left.width == 640, "Left half of 1280 is 0+640");
	require(right.x == 640 && right.width == 640, "Right half of 1280 is 640+640");

	// Odd widths and offset outputs: the halves still meet exactly.
	for (int width = 1; width < 400; ++width) {
		for (double fraction : {0.1, 0.33, 0.5, 0.501, 0.77}) {
			const auto l = snapSpan(1920, width, SnapSide::Left, fraction);
			const auto r = snapSpan(1920, width, SnapSide::Right, fraction);
			const long expected = std::lround(width * fraction);
			if (expected >= 1 && expected < width) {
				require(l.x + l.width == r.x, "Halves must share one edge");
				require(r.x + r.width == 1920 + width, "Right half must reach the edge");
			}
		}
	}
	require(pane::oppositeSide(SnapSide::Left) == SnapSide::Right,
		"Opposite of left is right");

	require(std::fabs(splitFractionAt(0, 1000, 300.0, 1, 1) - 0.3) < 1e-9,
		"The edge sets the fraction");
	require(std::fabs(splitFractionAt(100, 1000, 400.0, 1, 1) - 0.3) < 1e-9,
		"The area offset is subtracted");
	require(std::fabs(splitFractionAt(0, 1000, 50.0, 200, 300) - 0.2) < 1e-9,
		"The left minimum holds");
	require(std::fabs(splitFractionAt(0, 1000, 900.0, 200, 300) - 0.7) < 1e-9,
		"The right minimum holds");
	require(std::fabs(splitFractionAt(0, 1000, 990.0, 200, 0) - 0.99) < 1e-9,
		"A lone left window may grow to the far edge");
	require(std::fabs(splitFractionAt(0, 1000, 500.0, 600, 600) - 0.5) < 1e-9,
		"Minimums that do not fit share the width");

	std::cout << "Snap layout checks passed\n";
}
