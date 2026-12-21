// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_input_device;

namespace pane {

class Server;

// A libinput switch device (WLR_INPUT_DEVICE_SWITCH). Lid switch toggles
// go to PowerManager; other switch types (tablet mode) are ignored.
class Switch final {
public:
	static std::unique_ptr<Switch> create(Server& server,
		wlr_input_device* device);
	~Switch() = default;

	Switch(const Switch&) = delete;
	Switch& operator=(const Switch&) = delete;

	// True for a libinput device with a lid switch.
	[[nodiscard]] bool isLid() const noexcept { return lid_; }

private:
	Switch(Server& server, wlr_input_device* device) noexcept;

	static void handleToggle(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_{};
	bool lid_{};
	SignalListener toggleListener_;
	SignalListener destroyListener_;
};

} // namespace pane
