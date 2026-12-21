// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchPressRing.hpp"

namespace pane {

void TouchPressRing::remember(std::uint32_t serial, wlr_seat_client* client,
	std::int32_t seatId, double lx, double ly) noexcept {
	if (serial == 0 || !client) {
		return;
	}
	presses_[next_] = Press{serial, client, seatId, lx, ly};
	next_ = (next_ + 1) % capacity;
}

bool TouchPressRing::lookup(std::uint32_t serial, wlr_seat_client* client,
	double& lx, double& ly, std::int32_t& seatId) const noexcept {
	if (serial == 0 || !client) {
		return false;
	}
	// Empty slots hold serial 0, which can never match a live query.
	for (const auto& press : presses_) {
		if (press.serial == serial && press.client == client) {
			lx = press.lx;
			ly = press.ly;
			seatId = press.seatId;
			return true;
		}
	}
	return false;
}

} // namespace pane
