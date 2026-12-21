// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchPointTracker.hpp"

namespace pane {

void TouchPointTracker::note(std::int32_t seatId, wlr_seat_client* client,
	double lx, double ly) noexcept {
	points_[seatId] = Point{client, lx, ly};
}

void TouchPointTracker::forget(std::int32_t seatId) noexcept {
	points_.erase(seatId);
}

bool TouchPointTracker::lookup(
	std::int32_t seatId, double& lx, double& ly) const noexcept {
	const auto found = points_.find(seatId);
	if (found == points_.end()) {
		return false;
	}
	lx = found->second.lx;
	ly = found->second.ly;
	return true;
}

bool TouchPointTracker::sole(std::int32_t& seatId, wlr_seat_client*& client,
	double& lx, double& ly) const noexcept {
	if (points_.size() != 1) {
		return false;
	}
	const auto& [id, point] = *points_.begin();
	seatId = id;
	client = point.client;
	lx = point.lx;
	ly = point.ly;
	return true;
}

} // namespace pane
