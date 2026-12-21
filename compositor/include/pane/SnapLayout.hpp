// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane {

// The half of the work area a snapped window takes.
enum class SnapSide {
	Left,
	Right,
};

[[nodiscard]] SnapSide oppositeSide(SnapSide side) noexcept;

// A horizontal part of the work area, in layout coordinates.
struct SnapSpan {
	int x{};
	int width{};
};

// The part a snapped window takes when the work area [areaX, areaX +
// areaWidth) is split at `leftFraction` (the left part's share of the
// width). Both sides of one split meet at the same pixel, so two windows
// split by the same fraction neither overlap nor leave a gap.
[[nodiscard]] SnapSpan snapSpan(int areaX, int areaWidth, SnapSide side,
	double leftFraction) noexcept;

// The split fraction that puts the shared edge at layout x `edgeX`. The
// left part keeps at least `minLeft` pixels and the right part at least
// `minRight` (0 when that side has no window).
[[nodiscard]] double splitFractionAt(int areaX, int areaWidth, double edgeX,
	int minLeft, int minRight) noexcept;

} // namespace pane
