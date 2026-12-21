// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DisplayConfigWire.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

pane::ConfigEntry intEntry(const char* key, std::int32_t value) {
	pane::ConfigEntry entry;
	entry.key = key;
	entry.type = 'i';
	entry.intValue = value;
	return entry;
}

pane::ConfigEntry uintEntry(const char* key, std::uint32_t value) {
	pane::ConfigEntry entry;
	entry.key = key;
	entry.type = 'u';
	entry.uintValue = value;
	return entry;
}

pane::ConfigEntry doubleEntry(const char* key, double value) {
	pane::ConfigEntry entry;
	entry.key = key;
	entry.type = 'd';
	entry.doubleValue = value;
	return entry;
}

pane::ConfigEntry boolEntry(const char* key, bool value) {
	pane::ConfigEntry entry;
	entry.key = key;
	entry.type = 'b';
	entry.boolValue = value;
	return entry;
}

bool runEntries(pane::DisplayConfigBuilder& builder,
	const std::initializer_list<pane::ConfigEntry>& entries,
	const char*& detail) {
	for (const auto& entry : entries) {
		if (!pane::applyConfigEntry(builder, entry, detail)) {
			return false;
		}
	}
	return pane::finalizeConfig(builder, detail);
}

void checkAccepted() {
	// Full valid dict with canonical wire types.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder,
			{intEntry("width", 1920), intEntry("height", 1080),
				intEntry("refresh", 60000), doubleEntry("scale", 1.5),
				uintEntry("transform", 1), intEntry("x", 1920),
				intEntry("y", 0), boolEntry("enabled", true)},
			detail));
		const pane::DisplayConfig& config = builder.config;
		assert(config.hasMode && config.width == 1920);
		assert(config.height == 1080 && config.refresh == 60000);
		assert(config.hasScale && config.scale == 1.5);
		assert(config.hasTransform && config.transform == 1);
		assert(config.hasPosition && config.x == 1920 && config.y == 0);
		assert(config.hasEnabled && config.enabled);
	}
	// Empty dict is a no-op success.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder, {}, detail));
		assert(!builder.config.hasMode && !builder.config.hasScale &&
			!builder.config.hasTransform && !builder.config.hasPosition &&
			!builder.config.hasEnabled);
	}
	// Size without refresh leaves refresh at its default.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder,
			{intEntry("width", 1280), intEntry("height", 720)}, detail));
		assert(builder.config.hasMode && builder.config.refresh == 0);
	}
	// A lone refresh has no size to attach to and is ignored.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder, {intEntry("refresh", 60000)}, detail));
		assert(!builder.config.hasMode);
	}
	// Numeric coercion: QML and scripting clients send plain ints.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder, {intEntry("transform", 3)}, detail));
		assert(builder.config.hasTransform && builder.config.transform == 3);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder, {doubleEntry("scale", 2.0)}, detail));
		assert(builder.config.hasScale && builder.config.scale == 2.0);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder, {intEntry("scale", 2)}, detail));
		assert(builder.config.hasScale && builder.config.scale == 2.0);
	}
}

pane::ConfigEntry unsupportedEntry(const char* key) {
	pane::ConfigEntry entry;
	entry.key = key;
	entry.type = 0;
	return entry;
}

void checkIgnored() {
	// An unknown key is recorded and the known keys still apply.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder,
			{intEntry("bogus", 1), uintEntry("transform", 1),
				doubleEntry("scale", 2.0)},
			detail));
		assert(builder.ignoredKeys.size() == 1 &&
			builder.ignoredKeys[0] == "bogus");
		assert(builder.config.hasTransform && builder.config.transform == 1);
		assert(builder.config.hasScale && builder.config.scale == 2.0);
	}
	// An unknown key whose value had an unsupported type is ignored too.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(runEntries(builder,
			{unsupportedEntry("rotation_offset"), boolEntry("enabled", true)},
			detail));
		assert(builder.ignoredKeys.size() == 1 &&
			builder.ignoredKeys[0] == "rotation_offset");
		assert(builder.config.hasEnabled && builder.config.enabled);
	}
}

void checkRejected() {
	// A known key with an unsupported value type is still rejected.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {unsupportedEntry("scale")}, detail));
		assert(detail != nullptr);
	}
	// Unpaired companions.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {intEntry("width", 1920)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {intEntry("x", 10)}, detail));
		assert(detail != nullptr);
	}
	// Non-positive geometry.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder,
			{intEntry("width", 0), intEntry("height", 1080)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder,
			{intEntry("width", 1920), intEntry("height", -1080)},
			detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder,
			{intEntry("width", 1920), intEntry("height", 1080),
				intEntry("refresh", -1)},
			detail));
		assert(detail != nullptr);
	}
	// Non-positive or non-finite scale.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {doubleEntry("scale", 0.0)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {doubleEntry("scale", -1.0)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder,
			{doubleEntry("scale", std::numeric_limits<double>::infinity())},
			detail));
		assert(detail != nullptr);
	}
	// Out-of-range transform in either accepted spelling.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {uintEntry("transform", 9)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {intEntry("transform", -1)}, detail));
		assert(detail != nullptr);
	}
	// Wrong value types stay rejected.
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {doubleEntry("width", 1920.0)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {doubleEntry("transform", 1.0)}, detail));
		assert(detail != nullptr);
	}
	{
		pane::DisplayConfigBuilder builder;
		const char* detail{};
		assert(!runEntries(builder, {intEntry("enabled", 1)}, detail));
		assert(detail != nullptr);
	}
}

} // namespace

int main() {
	checkAccepted();
	checkIgnored();
	checkRejected();
	std::puts("pane-display-config-wire: all checks passed");
	return 0;
}
