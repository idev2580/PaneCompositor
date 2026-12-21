// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
	// Disarms without forgetting an ignored start zone (a restore animation
	// is still running).
	void disarm() noexcept;
	// The zone the next update reports is ignored until the drag leaves it.
	// Used when a drag restores a maximized or snapped window: the finger is
	// then still on the title bar, often inside the top maximize band, and
	// releasing it there would maximize the window again.
	void ignoreStartZone() noexcept;
	void reset() noexcept;
	[[nodiscard]] SnapTarget target() const noexcept { return target_; }
	[[nodiscard]] bool armed() const noexcept {
		return target_ != SnapTarget::None;
	}

private:
	SnapTarget target_{SnapTarget::None};
	SnapTarget ignoredZone_{SnapTarget::None};
	bool recordIgnoredZone_{};
};

} // namespace pane
