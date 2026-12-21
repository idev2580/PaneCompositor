// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputManager.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>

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
