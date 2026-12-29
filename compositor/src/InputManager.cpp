// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputManager.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>
#include <string_view>

namespace pane {

void InputManager::addDevice(wlr_input_device* device) {
	if (!device || device->type != WLR_INPUT_DEVICE_POINTER) {
		return;
	}
	if (std::find(devices_.begin(), devices_.end(), device) !=
		devices_.end()) {
		return;
	}
	devices_.push_back(device);
	applyScroll(device);
	applyTap(device);
}

void InputManager::removeDevice(wlr_input_device* device) {
	devices_.erase(
		std::remove(devices_.begin(), devices_.end(), device), devices_.end());
}

void InputManager::setTapToClick(bool enabled) {
	tapToClick_ = enabled;
	for (auto* device : devices_) {
		applyTap(device);
	}
}

void InputManager::setTouchpadNaturalScroll(bool enabled) {
	touchpadNaturalScroll_ = enabled;
	for (auto* device : devices_) {
		applyScroll(device);
	}
}

void InputManager::setMouseNaturalScroll(bool enabled) {
	mouseNaturalScroll_ = enabled;
	for (auto* device : devices_) {
		applyScroll(device);
	}
}

void InputManager::applyScroll(wlr_input_device* device) const {
	if (!wlr_input_device_is_libinput(device)) return;
	auto* handle = wlr_libinput_get_device_handle(device);
	if (!handle || !libinput_device_config_scroll_has_natural_scroll(handle)) return;

	auto* udev = libinput_device_get_udev_device(handle);
	if (!udev) return;
	const auto tagged = [udev](const char* key) {
		const char* value = udev_device_get_property_value(udev, key);
		return value && std::string_view{value} == "1";
	};
	const bool touchpad = tagged("ID_INPUT_TOUCHPAD");
	const bool mouse = tagged("ID_INPUT_MOUSE");
	udev_device_unref(udev);
	if (!touchpad && !mouse) return;

	const bool enabled = touchpad ? touchpadNaturalScroll_ : mouseNaturalScroll_;
	if (libinput_device_config_scroll_set_natural_scroll_enabled(handle, enabled) !=
		LIBINPUT_CONFIG_STATUS_SUCCESS) {
		wlr_log(WLR_ERROR, "Cannot set natural scrolling on %s",
			device->name ? device->name : "(unnamed)");
	}
}

void InputManager::applyTap(wlr_input_device* device) const {
	if (!device) {
		return;
	}
	// wlroots/libinput query APIs take mutable pointers but never modify
	// the device; the cast stays inside this read-only lookup.
	auto* query = const_cast<wlr_input_device*>(device);
	if (!wlr_input_device_is_libinput(query)) {
		return;
	}
	libinput_device* handle = wlr_libinput_get_device_handle(query);
	if (!handle) {
		return;
	}
	if (libinput_device_config_tap_get_finger_count(handle) <= 0) {
		return;
	}
	const bool enabled = tapToClick_;
	if (enabled &&
		libinput_device_config_tap_set_button_map(
			handle, LIBINPUT_CONFIG_TAP_MAP_LRM) !=
			LIBINPUT_CONFIG_STATUS_SUCCESS) {
		wlr_log(WLR_DEBUG, "Touchpad %s keeps its tap button map",
			device->name ? device->name : "(unnamed)");
	}
	if (libinput_device_config_tap_set_enabled(handle,
			enabled ? LIBINPUT_CONFIG_TAP_ENABLED
					: LIBINPUT_CONFIG_TAP_DISABLED) !=
		LIBINPUT_CONFIG_STATUS_SUCCESS) {
		wlr_log(WLR_DEBUG, "Touchpad %s kept tap-to-click %s",
			device->name ? device->name : "(unnamed)",
			enabled ? "off" : "on");
	}
}

} // namespace pane
