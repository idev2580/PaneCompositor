// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace pane {

// Pure per-screen touchscreen assignment policy (no wlroots types, so it
// unit-tests without a compositor). A TouchMap assigns touch device IDs
// (see TouchId) to output names; manual assignments win per output and
// stale names (disconnected outputs or devices) are dropped from the
// effective map.
using TouchMap = std::map<std::string, std::vector<std::string>>;

// One live touchscreen: stable ID plus the human-readable device name.
struct TouchDeviceInfo {
	std::string id;
	std::string name;
};

// Automatic rule: exactly one touchscreen and one output belong together,
// otherwise nothing is assigned.
[[nodiscard]] TouchMap resolveTouchAuto(
	const std::vector<std::string>& touches,
	const std::vector<std::string>& outputs);

// Effective map: the automatic rule overlaid with manual assignments.
[[nodiscard]] TouchMap resolveTouchEffective(const TouchMap& manual,
	const std::vector<std::string>& touches,
	const std::vector<std::string>& outputs);

// First output (map order) the device is assigned to, if any.
[[nodiscard]] std::optional<std::string> touchMapOutputFor(
	const TouchMap& map, const std::string& device);

} // namespace pane
