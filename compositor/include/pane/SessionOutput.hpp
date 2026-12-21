// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DisplayConfig.hpp"

#include <string_view>

namespace pane {

// Only keep values across a VT switch. The backend destroys both outputs
// and their mode lists, and a different monitor may return on a connector.
struct SessionOutput {
	DisplayInfo info;
	bool automatic{};

	[[nodiscard]] bool matches(std::string_view name, std::string_view make,
			std::string_view model, std::string_view serial) const {
		return info.name == name && info.make == make &&
			info.model == model && info.serial == serial;
	}

	[[nodiscard]] DisplayConfig config() const {
		DisplayConfig result;
		result.hasEnabled = true;
		result.enabled = info.enabled;
		result.hasMode = info.enabled && info.width > 0 && info.height > 0;
		result.width = info.width;
		result.height = info.height;
		result.refresh = info.refresh;
		result.hasScale = true;
		result.scale = info.scale;
		result.hasTransform = true;
		result.transform = info.transform;
		result.hasPosition = !automatic;
		result.x = info.x;
		result.y = info.y;
		return result;
	}
};

} // namespace pane
