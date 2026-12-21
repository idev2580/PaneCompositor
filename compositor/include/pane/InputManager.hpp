// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <vector>

struct wlr_input_device;

namespace pane {

// Global touchpad policy: tap-to-click on every capable pointer device.
// Applied to each device when it appears and re-applied to all devices
// when the setting changes. One finger taps left-click, two fingers
// right-click (libinput LRM tap map); devices without tap support
// (plain mice) are left alone. This is intentionally global, not
// per-device; per-device overrides remain a future extension.
class InputManager final {
public:
	InputManager() noexcept = default;

	InputManager(const InputManager&) = delete;
	InputManager& operator=(const InputManager&) = delete;

	void addDevice(wlr_input_device* device);
	void removeDevice(wlr_input_device* device);

	void setTapToClick(bool enabled);
	[[nodiscard]] bool tapToClick() const noexcept {
		return tapToClick_;
	}

private:
	void applyTap(wlr_input_device* device) const;

	bool tapToClick_{true};
	std::vector<wlr_input_device*> devices_;
};

} // namespace pane
