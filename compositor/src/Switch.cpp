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
	if (!switchDevice) {
		return nullptr;
	}
	auto result = std::unique_ptr<Switch>{new Switch{server, device}};
	result->toggleListener_.connect(switchDevice->events.toggle);
	result->destroyListener_.connect(device->events.destroy);
	wlr_log(WLR_INFO, "Configured switch %s",
		device->name ? device->name : "(unnamed)");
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
