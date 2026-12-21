// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DisplayConfig.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct sd_bus_message;

namespace pane {

// One ApplyOutput a{sv} entry with its wire type. Exactly one value field
// matches `type` ('i', 'u', 'd' or 'b'). `type` is 0 when the variant held
// any other D-Bus type; the value was skipped and no value field is set.
struct ConfigEntry {
	std::string key;
	char type{};
	std::int32_t intValue{};
	std::uint32_t uintValue{};
	double doubleValue{};
	bool boolValue{};
};

// Accumulates entries; pairing flags live here, not in DisplayConfig.
struct DisplayConfigBuilder {
	DisplayConfig config;
	bool hasWidth{};
	bool hasHeight{};
	bool hasX{};
	bool hasY{};
	// Keys this compositor does not know. They are ignored, not rejected,
	// so the rest of the config still applies.
	std::vector<std::string> ignoredKeys;
};

// Pure per-entry adjudication. An unknown key is recorded in
// builder.ignoredKeys and accepted. A known key with a wrong type or value
// returns false with detail set.
bool applyConfigEntry(DisplayConfigBuilder& builder, const ConfigEntry& entry,
	const char*& detail);
// Pure cross-field checks; sets config.hasMode/hasPosition. Returns false
// with detail set on rejection.
bool finalizeConfig(DisplayConfigBuilder& builder, const char*& detail);

// Thin sd-bus front end: walks an "a{sv}" dict and folds entries through
// the pure functions above. Returns 0 on success, -1 on malformed input
// with detail set for the error reply. ignoredKeys receives the unknown
// keys, for the caller to log.
int parseDisplayConfig(sd_bus_message* message, DisplayConfig& config,
	std::vector<std::string>& ignoredKeys, const char*& detail);

} // namespace pane
