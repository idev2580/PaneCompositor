// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DisplayConfigWire.hpp"

#include <systemd/sd-bus.h>

#include <cmath>
#include <utility>

namespace pane {

bool applyConfigEntry(DisplayConfigBuilder& builder, const ConfigEntry& entry,
	const char*& detail) {
	const std::string& key = entry.key;
	if (key == "width" || key == "height" || key == "refresh" || key == "x" ||
		key == "y") {
		if (entry.type != 'i') {
			detail = "width, height, refresh, x and y must be int32";
			return false;
		}
		if (key == "width") {
			builder.config.width = entry.intValue;
			builder.hasWidth = true;
		} else if (key == "height") {
			builder.config.height = entry.intValue;
			builder.hasHeight = true;
		} else if (key == "refresh") {
			builder.config.refresh = entry.intValue;
		} else if (key == "x") {
			builder.config.x = entry.intValue;
			builder.hasX = true;
		} else {
			builder.config.y = entry.intValue;
			builder.hasY = true;
		}
		return true;
	}
	if (key == "scale") {
		if (entry.type == 'd') {
			builder.config.scale = entry.doubleValue;
		} else if (entry.type == 'i') {
			builder.config.scale = entry.intValue;
		} else {
			detail = "scale must be a double or an int32";
			return false;
		}
		builder.config.hasScale = true;
		return true;
	}
	if (key == "transform") {
		if (entry.type == 'u') {
			builder.config.transform = entry.uintValue;
		} else if (entry.type == 'i' && entry.intValue >= 0) {
			builder.config.transform =
				static_cast<std::uint32_t>(entry.intValue);
		} else {
			detail = "transform must be a uint32 or a non-negative int32";
			return false;
		}
		builder.config.hasTransform = true;
		return true;
	}
	if (key == "enabled") {
		if (entry.type != 'b') {
			detail = "enabled must be a boolean";
			return false;
		}
		builder.config.enabled = entry.boolValue;
		builder.config.hasEnabled = true;
		return true;
	}
	builder.ignoredKeys.push_back(key);
	return true;
}

bool finalizeConfig(DisplayConfigBuilder& builder, const char*& detail) {
	if (builder.hasWidth != builder.hasHeight) {
		detail = "width and height must be set together";
		return false;
	}
	if (builder.hasX != builder.hasY) {
		detail = "x and y must be set together";
		return false;
	}
	builder.config.hasMode = builder.hasWidth;
	builder.config.hasPosition = builder.hasX;
	if (builder.config.hasMode &&
		(builder.config.width <= 0 || builder.config.height <= 0 ||
			builder.config.refresh < 0)) {
		detail = "width and height must be positive";
		return false;
	}
	if (builder.config.hasScale &&
		!(builder.config.scale > 0.0 && std::isfinite(builder.config.scale))) {
		detail = "scale must be a positive finite number";
		return false;
	}
	if (builder.config.hasTransform && builder.config.transform > 7) {
		detail = "transform must be in the range 0-7";
		return false;
	}
	return true;
}

int parseDisplayConfig(sd_bus_message* message, DisplayConfig& config,
	std::vector<std::string>& ignoredKeys, const char*& detail) {
	DisplayConfigBuilder builder;
	if (sd_bus_message_enter_container(message, 'a', "{sv}") < 0) {
		detail = "Malformed config dict";
		return -1;
	}
	int entered{};
	while ((entered = sd_bus_message_enter_container(message, 'e', "sv")) >
		0) {
		const char* key{};
		char type{};
		const char* contents{};
		const bool keyOk = sd_bus_message_read(message, "s", &key) >= 0 &&
			sd_bus_message_enter_container(message, 'v', nullptr) >= 0 &&
			sd_bus_message_peek_type(message, &type, &contents) >= 0;
		ConfigEntry entry;
		bool entryOk = keyOk;
		if (keyOk) {
			entry.key = key ? key : "";
			entry.type = type;
			switch (type) {
			case 'i':
				entryOk = sd_bus_message_read_basic(message, 'i',
								  &entry.intValue) >= 0;
				break;
			case 'u':
				entryOk = sd_bus_message_read_basic(message, 'u',
								  &entry.uintValue) >= 0;
				break;
			case 'd':
				entryOk = sd_bus_message_read_basic(message, 'd',
								  &entry.doubleValue) >= 0;
				break;
			case 'b': {
				int raw{};
				entryOk =
					sd_bus_message_read_basic(message, 'b', &raw) >= 0;
				entry.boolValue = raw != 0;
				break;
			}
			default:
				// Any other type: skip the value. applyConfigEntry ignores
				// it for an unknown key and rejects it for a known one.
				entry.type = 0;
				entryOk = sd_bus_message_skip(message, nullptr) >= 0;
				break;
			}
		}
		sd_bus_message_exit_container(message);
		sd_bus_message_exit_container(message);
		if (!entryOk) {
			detail = "Malformed config entry";
			return -1;
		}
		if (!applyConfigEntry(builder, entry, detail)) {
			return -1;
		}
	}
	if (entered < 0) {
		detail = "Malformed config dict";
		return -1;
	}
	sd_bus_message_exit_container(message);
	if (!finalizeConfig(builder, detail)) {
		return -1;
	}
	config = builder.config;
	ignoredKeys = std::move(builder.ignoredKeys);
	return 0;
}

} // namespace pane
