// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchMapper.hpp"

#include "pane/Cursor.hpp"
#include "pane/Output.hpp"
#include "pane/Server.hpp"
#include "pane/TouchId.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {
namespace {

std::vector<std::string> idsOf(
	const std::vector<TouchDeviceInfo>& devices) {
	std::vector<std::string> ids;
	for (const auto& device : devices) {
		ids.push_back(device.id);
	}
	return ids;
}

} // namespace

TouchMapper::TouchMapper(Server& server) noexcept : server_{server} {}

void TouchMapper::addDevice(wlr_input_device* device) {
	if (!device) {
		return;
	}
	if (std::find(devices_.begin(), devices_.end(), device) !=
		devices_.end()) {
		return;
	}
	devices_.push_back(device);
}

void TouchMapper::removeDevice(wlr_input_device* device) {
	devices_.erase(
		std::remove(devices_.begin(), devices_.end(), device), devices_.end());
}

void TouchMapper::setOutputTouch(
	std::string_view output, std::vector<std::string> touches) {
	if (touches.empty()) {
		manual_.erase(std::string{output});
	} else {
		manual_[std::string{output}] = std::move(touches);
	}
}

std::vector<std::string> TouchMapper::outputTouch(
	std::string_view output) const {
	const TouchMap effective = resolveTouchEffective(
		manual_, idsOf(touchDevices()), server_.outputNames());
	const auto found = effective.find(std::string{output});
	return found != effective.end() ? found->second
									: std::vector<std::string>{};
}

std::vector<TouchDeviceInfo> TouchMapper::touchDevices() const {
	std::vector<TouchDeviceInfo> infos;
	for (const auto* device : devices_) {
		if (!device) {
			continue;
		}
		TouchDeviceInfo info{touchIdFor(device),
			device->name ? device->name : ""};
		const bool known = std::any_of(infos.begin(), infos.end(),
			[&info](const TouchDeviceInfo& candidate) {
				return candidate.id == info.id;
			});
		if (!known) {
			infos.push_back(std::move(info));
		}
	}
	std::sort(infos.begin(), infos.end(),
		[](const TouchDeviceInfo& left, const TouchDeviceInfo& right) {
			return left.name < right.name ||
				(left.name == right.name && left.id < right.id);
		});
	return infos;
}

std::optional<std::string> TouchMapper::outputForDevice(
	std::string_view device) const {
	const TouchMap effective = resolveTouchEffective(
		manual_, idsOf(touchDevices()), server_.outputNames());
	return touchMapOutputFor(effective, std::string{device});
}

void TouchMapper::refresh() {
	for (auto* device : devices_) {
		wlr_output* target = nullptr;
		if (device) {
			if (const auto output = outputForDevice(touchIdFor(device))) {
				if (const Output* found = server_.findOutput(*output)) {
					target = found->wlrOutput();
				}
			}
		}
		wlr_log(WLR_DEBUG, "Mapped touch %s to %s",
			device && device->name ? device->name : "(unnamed)",
			target && target->name ? target->name : "(spanning layout)");
		server_.cursor().mapInputToOutput(device, target);
	}
	// A manual assignment whose IDs are all gone shadows the automatic
	// rule with nothing, so touches span the layout instead of the
	// screen. That misplaces every tap; say so loudly.
	for (const auto& [output, ids] : manual_) {
		if (!ids.empty() && server_.findOutput(output) &&
			outputTouch(output).empty()) {
			wlr_log(WLR_ERROR,
				"Manual touch mapping for output %s names no live device; touches span the layout",
				output.c_str());
		}
	}
}

} // namespace pane
