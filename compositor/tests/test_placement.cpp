// Focused tests for initial toplevel placement. No framework: plain checks
// that fail loudly in any build type (including NDEBUG).
#include "pane/Placement.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(const char* name, pane::Point expected, pane::Point actual) {
	if (expected == actual) {
		std::printf("ok: %s -> (%d,%d)\n", name, actual.x, actual.y);
	} else {
		std::printf("FAIL: %s -> expected (%d,%d), got (%d,%d)\n", name,
			expected.x, expected.y, actual.x, actual.y);
		++failures;
	}
}

} // namespace

int main() {
	// 1280x720 output with a 44px TopBar: usable area starts at y=44.
	const wlr_box usable{0, 44, 1280, 676};
	check("first window below TopBar", pane::Point{0, 44},
		pane::initialViewPosition(usable, 800, 600, 0));
	check("cascade step 1", pane::Point{32, 76},
		pane::initialViewPosition(usable, 800, 600, 1));
	check("cascade step 2", pane::Point{64, 108},
		pane::initialViewPosition(usable, 800, 600, 2));
	// Height travel is only 76px, so y clamps while x keeps cascading.
	check("cascade clamps to usable area", pane::Point{96, 120},
		pane::initialViewPosition(usable, 800, 600, 3));
	// x wraps back to the origin once the cascade would leave the area.
	check("cascade wraps around", pane::Point{0, 120},
		pane::initialViewPosition(usable, 800, 600, 16));
	// Oversized windows pin to the usable origin.
	check("oversized window clamps to origin", pane::Point{0, 44},
		pane::initialViewPosition(usable, 2000, 2000, 5));
	// Degenerate client size still lands inside the usable area.
	check("zero-size view lands at origin", pane::Point{10, 20},
		pane::initialViewPosition(wlr_box{10, 20, 300, 200}, 0, 0, 0));
	// Without an output there is no usable area; fall back to its origin.
	check("empty usable area falls back", pane::Point{0, 0},
		pane::initialViewPosition(wlr_box{0, 0, 0, 0}, 100, 100, 0));

	if (failures == 0) {
		std::puts("placement: all tests passed");
		return 0;
	}
	std::printf("placement: %d test(s) failed\n", failures);
	return 1;
}
