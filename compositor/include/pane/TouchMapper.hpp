// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/TouchMapping.hpp"

#include <string>
#include <string_view>
#include <vector>

struct wlr_input_device;

namespace pane {

class Server;

// Explicit per-screen touchscreen assignment: output name -> touch device
// IDs. Manual assignments win; outputs without one fall back to the
// automatic rule. The resolved mapping is applied with
// wlr_cursor_map_input_to_output, which also makes wlroots rotate touch
// coordinates by the mapped output's transform, so Touch consumes the
// cursor-level touch signals to receive pre-rotated coordinates.
class TouchMapper final {
public:
	explicit TouchMapper(Server& server) noexcept;

	TouchMapper(const TouchMapper&) = delete;
	TouchMapper& operator=(const TouchMapper&) = delete;

	void addDevice(wlr_input_device* device);
	void removeDevice(wlr_input_device* device);

	// Assigns touchscreens to an output. An empty list clears the manual
	// assignment (back to automatic).
	void setOutputTouch(
		std::string_view output, std::vector<std::string> touches);
	// Effective assignment (manual or automatic) for one output.
	[[nodiscard]] std::vector<std::string> outputTouch(
		std::string_view output) const;
	[[nodiscard]] std::vector<TouchDeviceInfo> touchDevices() const;
	[[nodiscard]] std::optional<std::string> outputForDevice(
		std::string_view device) const;
	void refresh();

private:
	Server& server_;
	TouchMap manual_;
	std::vector<wlr_input_device*> devices_;
};

} // namespace pane
