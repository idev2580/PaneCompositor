// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DisplayConfig.hpp"

#include <cstdint>

struct wl_list;
struct wlr_output_mode;

namespace pane {

// Collects backend modes into DisplayMode entries, marking the current one.
DisplayModeList collectModes(wl_list* modes, const wlr_output_mode* current);

// Backends without a mode list still have a current state: report it as the
// single known-good mode so clients can offer a real option. Never invents
// resolutions; with valid dimensions the list gains one preferred+current
// entry, otherwise it passes through unchanged.
DisplayModeList withCurrentModeReport(DisplayModeList modes,
	std::int32_t width, std::int32_t height, std::int32_t refresh);

} // namespace pane
