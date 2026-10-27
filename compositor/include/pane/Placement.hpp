#pragma once

#include "pane/Wlroots.hpp"

#include <cstdint>

namespace pane {

struct Point {
	int x{};
	int y{};
	bool operator==(const Point&) const = default;
};

// Cascade position for a new toplevel of the given size inside usableArea.
// The first window lands at the usable origin; later windows step diagonally
// and wrap back once they would leave the area. Oversized windows pin to
// the origin, and an empty usable area falls back to its own origin.
[[nodiscard]] Point initialViewPosition(const wlr_box& usableArea,
	int viewWidth, int viewHeight, std::uint64_t cascadeIndex) noexcept;

} // namespace pane
