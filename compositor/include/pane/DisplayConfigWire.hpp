#pragma once

#include "pane/DisplayConfig.hpp"

#include <cstdint>
#include <string>

struct sd_bus_message;

namespace pane {

// One ApplyOutput a{sv} entry with its wire type. Exactly one value field
// matches `type` ('i', 'u', 'd' or 'b').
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
};

// Pure per-entry adjudication. Returns false with detail set on rejection.
bool applyConfigEntry(DisplayConfigBuilder& builder, const ConfigEntry& entry,
	const char*& detail);
// Pure cross-field checks; sets config.hasMode/hasPosition. Returns false
// with detail set on rejection.
bool finalizeConfig(DisplayConfigBuilder& builder, const char*& detail);

// Thin sd-bus front end: walks an "a{sv}" dict and folds entries through
// the pure functions above. Returns 0 on success, -1 on malformed input
// with detail set for the error reply.
int parseDisplayConfig(sd_bus_message* message, DisplayConfig& config,
	const char*& detail);

} // namespace pane
