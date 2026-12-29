// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <vector>

struct wlr_input_device;

namespace pane {

// Apply tap-to-click and independent mouse and touchpad scroll settings
// when devices appear and whenever the corresponding policy changes.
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

	void setTouchpadNaturalScroll(bool enabled);
	[[nodiscard]] bool touchpadNaturalScroll() const noexcept {
		return touchpadNaturalScroll_;
	}

	void setMouseNaturalScroll(bool enabled);
	[[nodiscard]] bool mouseNaturalScroll() const noexcept {
		return mouseNaturalScroll_;
	}

private:
	void applyTap(wlr_input_device* device) const;
	void applyScroll(wlr_input_device* device) const;

	bool tapToClick_{true};
	bool touchpadNaturalScroll_{false};
	bool mouseNaturalScroll_{false};
	std::vector<wlr_input_device*> devices_;
};

} // namespace pane
