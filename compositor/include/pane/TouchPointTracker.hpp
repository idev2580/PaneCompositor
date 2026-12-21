// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>

struct wlr_seat_client;

namespace pane {

// Live seat touch points with their owning client and current layout
// position, updated on every down/motion and dropped on up/cancel.
// Lets a move/resize request that quotes no known touch serial (stale
// or synthesized serials) still be recognized as finger-driven when
// exactly one finger is down and no pointer button is held. Pure value
// type, no wlroots calls, so it unit-tests alone.
class TouchPointTracker final {
public:
	TouchPointTracker() noexcept = default;

	TouchPointTracker(const TouchPointTracker&) = delete;
	TouchPointTracker& operator=(const TouchPointTracker&) = delete;

	void note(std::int32_t seatId, wlr_seat_client* client, double lx,
		double ly) noexcept;
	void forget(std::int32_t seatId) noexcept;
	[[nodiscard]] bool lookup(
		std::int32_t seatId, double& lx, double& ly) const noexcept;
	[[nodiscard]] bool sole(std::int32_t& seatId, wlr_seat_client*& client,
		double& lx, double& ly) const noexcept;
	[[nodiscard]] std::size_t size() const noexcept {
		return points_.size();
	}

private:
	struct Point {
		wlr_seat_client* client{};
		double lx{};
		double ly{};
	};

	std::map<std::int32_t, Point> points_;
};

} // namespace pane
