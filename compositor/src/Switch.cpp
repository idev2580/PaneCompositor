// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Switch.hpp"

#include "pane/PowerManager.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

Switch::Switch(Server& server, wlr_input_device* device) noexcept
	: server_{server}, device_{device},
	  toggleListener_{this, &Switch::handleToggle},
	  destroyListener_{this, &Switch::handleDestroy} {}

std::unique_ptr<Switch> Switch::create(Server& server,
		wlr_input_device* device) {
	wlr_switch* switchDevice = wlr_switch_from_input_device(device);
	auto result = std::unique_ptr<Switch>{new Switch{server, device}};
	if (wlr_input_device_is_libinput(device)) {
		libinput_device* handle = wlr_libinput_get_device_handle(device);
		result->lid_ = handle &&
			libinput_device_switch_has_switch(handle, LIBINPUT_SWITCH_LID) > 0;
	}
	result->toggleListener_.connect(switchDevice->events.toggle);
	result->destroyListener_.connect(device->events.destroy);
	wlr_log(WLR_INFO, "Configured switch %s%s",
		device->name ? device->name : "(unnamed)",
		result->lid_ ? " (lid)" : "");
	return result;
}

void Switch::handleToggle(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<Switch>(listener);
	const auto& event = *static_cast<wlr_switch_toggle_event*>(data);
	if (event.switch_type != WLR_SWITCH_TYPE_LID) {
		return;
	}
	// libinput: the lid switch is "on" while the lid is closed.
	self.server_.powerManager().handleLidSwitch(
		event.switch_state == WLR_SWITCH_STATE_ON);
}

void Switch::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<Switch>(listener);
	self.device_ = nullptr;
	self.server_.removeSwitch(self);
}

} // namespace pane
