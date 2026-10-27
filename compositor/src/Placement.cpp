#include "pane/Placement.hpp"

#include <algorithm>
#include <cstdint>

namespace pane {
namespace {

constexpr int kCascadeStep = 32;

} // namespace

Point initialViewPosition(const wlr_box& usableArea,
		int viewWidth, int viewHeight, std::uint64_t cascadeIndex) noexcept {
	if (usableArea.width <= 0 || usableArea.height <= 0) {
		return Point{usableArea.x, usableArea.y};
	}
	viewWidth = std::clamp(viewWidth, 1, usableArea.width);
	viewHeight = std::clamp(viewHeight, 1, usableArea.height);
	const int travelX = usableArea.width - viewWidth;
	const int travelY = usableArea.height - viewHeight;
	const auto spanX = static_cast<std::uint64_t>(travelX) +
		static_cast<std::uint64_t>(kCascadeStep);
	const auto spanY = static_cast<std::uint64_t>(travelY) +
		static_cast<std::uint64_t>(kCascadeStep);
	const int offsetX =
		static_cast<int>((cascadeIndex * kCascadeStep) % spanX);
	const int offsetY =
		static_cast<int>((cascadeIndex * kCascadeStep) % spanY);
	return Point{usableArea.x + std::min(offsetX, travelX),
		usableArea.y + std::min(offsetY, travelY)};
}

} // namespace pane
