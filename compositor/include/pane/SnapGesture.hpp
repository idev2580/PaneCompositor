#pragma once

namespace pane {

// Where a dragged window goes when it is released.
enum class SnapTarget {
	None,
	Maximize,
	LeftHalf,
	RightHalf,
};

// Tracks the trigger zone a window drag is in. The caller passes the zone
// the pointer (or finger) is in on every motion; the gesture is armed while
// that zone is a target, and releasing the drag applies it.
class SnapGesture final {
public:
	void update(SnapTarget zone) noexcept;
	void reset() noexcept;
	[[nodiscard]] SnapTarget target() const noexcept { return target_; }
	[[nodiscard]] bool armed() const noexcept {
		return target_ != SnapTarget::None;
	}

private:
	SnapTarget target_{SnapTarget::None};
};

} // namespace pane
