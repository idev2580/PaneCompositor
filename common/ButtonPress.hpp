// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cmath>
#include <cstdint>

namespace pane {

// One touch click candidate. Supply timestamps from the same millisecond
// clock, or start at zero and pass elapsed milliseconds. Unsigned differences
// also handle a wlroots event clock wrapping during the press.
class ButtonPress final {
public:
	enum class Result { None, Left, Right };

	[[nodiscard]] bool active() const noexcept { return active_; }
	void cancel() noexcept { active_ = false; }

	bool start(std::int32_t id, double x, double y, std::uint32_t timeMs,
			bool inside, std::uint32_t holdMs = 800, double distance = 10) noexcept {
		// A second contact cancels rather than replacing the first.
		if (active_ || !inside || !std::isfinite(x) || !std::isfinite(y)
				|| !(distance > 0)) {
			cancel();
			return false;
		}
		id_ = id;
		x_ = x;
		y_ = y;
		startMs_ = timeMs;
		holdMs_ = holdMs;
		distance_ = distance;
		active_ = true;
		return true;
	}

	bool move(std::int32_t id, double x, double y, bool inside) noexcept {
		active_ = active_ && id == id_ && inside
			&& std::hypot(x - x_, y - y_) < distance_;
		return active_;
	}

	Result expiry(std::uint32_t timeMs) noexcept {
		if (!active_ || timeMs - startMs_ < holdMs_) return Result::None;
		cancel();
		return Result::Right;
	}

	Result release(std::int32_t id, double x, double y, std::uint32_t timeMs,
			bool inside) noexcept {
		if (!move(id, x, y, inside)) return Result::None;
		if (expiry(timeMs) == Result::Right) return Result::Right;
		cancel();
		return Result::Left;
	}

private:
	bool active_{};
	std::int32_t id_{};
	double x_{};
	double y_{};
	std::uint32_t startMs_{};
	std::uint32_t holdMs_{};
	double distance_{};
};

} // namespace pane
