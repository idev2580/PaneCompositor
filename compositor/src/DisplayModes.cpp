// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DisplayModes.hpp"

#include "pane/Wlroots.hpp"

namespace pane {

DisplayModeList collectModes(wl_list* modes, const wlr_output_mode* current) {
	DisplayModeList result;
	if (!modes) {
		return result;
	}
	struct wlr_output_mode* mode = nullptr;
	wl_list_for_each(mode, modes, link) {
		result.push_back(DisplayMode{
			.width = mode->width,
			.height = mode->height,
			.refresh = mode->refresh,
			.preferred = mode->preferred,
			.current = mode == current,
		});
	}
	return result;
}

DisplayModeList withCurrentModeReport(DisplayModeList modes,
	std::int32_t width, std::int32_t height, std::int32_t refresh) {
	if (!modes.empty() || width <= 0 || height <= 0) {
		return modes;
	}
	modes.push_back(DisplayMode{
		.width = width,
		.height = height,
		.refresh = refresh,
		.preferred = true,
		.current = true,
	});
	return modes;
}

} // namespace pane
