// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <string>

struct wlr_input_device;

namespace pane {

// Stable identity for a touchscreen, mirroring the monitor-ID scheme:
// "touch:<name>|<vendor>:<product>|<serial>|<path>". libinput-backed
// devices resolve vendor/product IDs plus the udev ID_SERIAL/ID_PATH
// properties; anything else falls back to the name alone (empty
// segments). IDs are opaque: compared, never parsed.
[[nodiscard]] std::string touchIdFor(const wlr_input_device* device);

// Pure formatter (unit-tested). Null parts become empty segments.
[[nodiscard]] std::string formatTouchId(const char* name, bool hasIds,
	unsigned vendor, unsigned product, const char* serial, const char* path);

} // namespace pane
