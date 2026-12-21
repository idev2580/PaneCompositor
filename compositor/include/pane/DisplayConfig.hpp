// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pane {

// A video mode reported by an output. Refresh is in mHz and may be zero
// when the backend does not know it.
struct DisplayMode {
	std::int32_t width{};
	std::int32_t height{};
	std::int32_t refresh{};
	bool preferred{};
	bool current{};
};

// A snapshot of one output's current state. Position (x, y) is in layout
// coordinates and transform uses wl_output_transform values (0-7).
// make/model/serial come from the backend (EDID on DRM) and identify the
// physical monitor; they may be empty when the backend does not know them.
struct DisplayInfo {
	std::int32_t logicalWidth{};
	std::int32_t logicalHeight{};
	std::string name;
	std::string description;
	std::string make;
	std::string model;
	std::string serial;
	std::int32_t width{};
	std::int32_t height{};
	std::int32_t physWidth{};
	std::int32_t physHeight{};
	std::int32_t refresh{};
	double scale{1.0};
	std::uint32_t transform{};
	std::int32_t x{};
	std::int32_t y{};
	bool enabled{};
	bool primary{};
};

// A partial output reconfiguration. Only fields with their `has*` flag set
// are applied; everything else is left untouched.
struct DisplayConfig {
	bool hasMode{};
	std::int32_t width{};
	std::int32_t height{};
	// Refresh in mHz. Zero matches any refresh of the given size.
	std::int32_t refresh{};
	bool hasScale{};
	double scale{1.0};
	bool hasTransform{};
	std::uint32_t transform{};
	bool hasPosition{};
	std::int32_t x{};
	std::int32_t y{};
	bool hasEnabled{};
	bool enabled{true};
};

using DisplayModeList = std::vector<DisplayMode>;

} // namespace pane
