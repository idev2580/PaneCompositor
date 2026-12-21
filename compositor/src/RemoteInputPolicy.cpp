// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/RemoteInputPolicy.hpp"

#include <algorithm>

namespace pane::remote_input {

std::uint32_t sanitizeDeviceMask(std::uint32_t devices) noexcept {
	return devices & RemoteDeviceType::All;
}

bool resolveOutputPoint(double localX, double localY, int outX, int outY,
	int outW, int outH, double& layoutX, double& layoutY) noexcept {
	if (outW <= 0 || outH <= 0) {
		return false;
	}
	layoutX = static_cast<double>(outX) +
		std::clamp(localX, 0.0, static_cast<double>(outW));
	layoutY = static_cast<double>(outY) +
		std::clamp(localY, 0.0, static_cast<double>(outH));
	return true;
}

} // namespace pane::remote_input
