// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchId.hpp"

#include "pane/Wlroots.hpp"

#include <cstdio>

namespace pane {
namespace {

std::string safePart(const char* part) {
	return part ? part : "";
}

} // namespace

std::string formatTouchId(const char* name, bool hasIds, unsigned vendor,
	unsigned product, const char* serial, const char* path) {
	char ids[16]{};
	if (hasIds) {
		std::snprintf(ids, sizeof(ids), "%04x:%04x", vendor, product);
	}
	return "touch:" + safePart(name) + "|" + ids + "|" + safePart(serial) +
		"|" + safePart(path);
}

std::string touchIdFor(const wlr_input_device* device) {
	const char* name = device ? device->name : nullptr;
	// wlroots/libinput query APIs take mutable pointers but never modify
	// the device; the cast stays inside this read-only helper.
	auto* query = const_cast<wlr_input_device*>(device);
	if (!device || !wlr_input_device_is_libinput(query)) {
		return formatTouchId(name, false, 0, 0, nullptr, nullptr);
	}
	libinput_device* handle = wlr_libinput_get_device_handle(query);
	if (!handle) {
		return formatTouchId(name, false, 0, 0, nullptr, nullptr);
	}
	const unsigned vendor = libinput_device_get_id_vendor(handle);
	const unsigned product = libinput_device_get_id_product(handle);
	std::string serial;
	std::string path;
	// The udev handle arrives with a refcount for us; release it after
	// copying out the properties (libinput docs).
	if (udev_device* udev = libinput_device_get_udev_device(handle)) {
		serial = safePart(udev_device_get_property_value(udev, "ID_SERIAL"));
		path = safePart(udev_device_get_property_value(udev, "ID_PATH"));
		udev_device_unref(udev);
	}
	return formatTouchId(
		name, true, vendor, product, serial.c_str(), path.c_str());
}

} // namespace pane
