// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/EisClient.hpp"

#include "pane/EisInputBridge.hpp"
#include "pane/Output.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <libeis.h>
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace pane {
namespace {

std::uint32_t eventTimeMsec(eis_event* event) noexcept {
	const std::uint64_t usec = eis_event_get_time(event);
	if (usec == 0) {
		return EisInputBridge::nowMsec();
	}
	return static_cast<std::uint32_t>(usec / 1000ULL);
}

int writeMemfd(const char* data, std::size_t size) {
	const int fd = ::memfd_create("pane-eis-keymap", MFD_CLOEXEC);
	if (fd < 0) {
		return -1;
	}
	std::size_t written = 0;
	while (written < size) {
		const ssize_t rc = ::write(fd, data + written, size - written);
		if (rc <= 0) {
			::close(fd);
			return -1;
		}
		written += static_cast<std::size_t>(rc);
	}
	return fd;
}

} // namespace

EisClient::EisClient(Server& server, EisInputBridge& bridge,
	std::string sessionId, std::uint32_t allowedDevices, eis_client* client)
	: server_{server},
	  bridge_{bridge},
	  sessionId_{std::move(sessionId)},
	  allowedDevices_{allowedDevices},
	  client_{eis_client_ref(client)} {
	eis_client_set_user_data(client_, this);
}

EisClient::~EisClient() {
	releaseAllInputs();
	destroyDevice(relativePointer_);
	destroyDevice(absolutePointer_);
	destroyDevice(keyboard_);
	destroyDevice(touch_);
	if (seat_) {
		eis_seat_remove(seat_);
		eis_seat_unref(seat_);
		seat_ = nullptr;
	}
	if (client_) {
		eis_client_set_user_data(client_, nullptr);
		eis_client_unref(client_);
		client_ = nullptr;
	}
}

void EisClient::connect() {
	if (!client_) {
		return;
	}
	if (!eis_client_is_sender(client_)) {
		wlr_log(WLR_INFO,
			"Disconnecting non-sender EIS client on session %s",
			sessionId_.c_str());
		eis_client_disconnect(client_);
		return;
	}
	eis_client_connect(client_);
	seat_ = eis_client_new_seat(client_, "seat0");
	if (!seat_) {
		eis_client_disconnect(client_);
		return;
	}
	if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_POINTER);
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_POINTER_ABSOLUTE);
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_BUTTON);
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_SCROLL);
	}
	if ((allowedDevices_ & RemoteDeviceType::Keyboard) != 0U) {
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_KEYBOARD);
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_TEXT);
	}
	if ((allowedDevices_ & RemoteDeviceType::Touch) != 0U) {
		eis_seat_configure_capability(seat_, EIS_DEVICE_CAP_TOUCH);
	}
	eis_seat_add(seat_);
}

void EisClient::disconnect() {
	releaseAllInputs();
	if (client_) {
		eis_client_disconnect(client_);
	}
}

void EisClient::destroyDevice(eis_device*& device) {
	if (!device) {
		return;
	}
	if (device == touch_) {
		bridge_.cancelTouches(sessionId_);
		pendingTouchFrame_ = false;
	}
	eis_device_remove(device);
	eis_device_unref(device);
	device = nullptr;
}

EisClient::Origin EisClient::addOutputRegions(eis_device* device) {
	Origin origin;
	for (wlr_output* output : server_.layoutOutputs()) {
		if (!output || !output->enabled) {
			continue;
		}
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &box);
		origin.x = std::min(origin.x, box.x);
		origin.y = std::min(origin.y, box.y);
	}
	for (wlr_output* output : server_.layoutOutputs()) {
		if (!output || !output->enabled) {
			continue;
		}
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &box);
		if (box.width <= 0 || box.height <= 0) {
			continue;
		}
		eis_region* region = eis_device_new_region(device);
		if (!region) {
			continue;
		}
		eis_region_set_offset(region,
			static_cast<std::uint32_t>(box.x - origin.x),
			static_cast<std::uint32_t>(box.y - origin.y));
		eis_region_set_size(region, static_cast<std::uint32_t>(box.width),
			static_cast<std::uint32_t>(box.height));
		if (output->scale > 0.0F) {
			eis_region_set_physical_scale(
				region, static_cast<double>(output->scale));
		}
		if (output->name) {
			eis_region_set_mapping_id(region, output->name);
		}
		eis_region_add(region);
		eis_region_unref(region);
	}
	return origin;
}

void EisClient::attachKeymap(eis_device* device) {
	xkb_keymap* map = bridge_.keymap();
	if (!map) {
		return;
	}
	char* str = xkb_keymap_get_as_string(map, XKB_KEYMAP_FORMAT_TEXT_V1);
	if (!str) {
		return;
	}
	const std::size_t size = std::strlen(str) + 1;
	const int fd = writeMemfd(str, size);
	std::free(str);
	if (fd < 0) {
		return;
	}
	if (eis_keymap* km =
			eis_device_new_keymap(device, EIS_KEYMAP_TYPE_XKB, fd, size)) {
		eis_keymap_add(km);
		eis_keymap_unref(km);
	}
	::close(fd);
}

void EisClient::createRelativePointer() {
	if (relativePointer_ || !seat_) {
		return;
	}
	eis_device* dev = eis_seat_new_device(seat_);
	if (!dev) {
		return;
	}
	eis_device_configure_type(dev, EIS_DEVICE_TYPE_VIRTUAL);
	eis_device_configure_name(dev, "pane-eis-pointer");
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_POINTER);
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_BUTTON);
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_SCROLL);
	eis_device_add(dev);
	eis_device_resume(dev);
	relativePointer_ = dev;
}

void EisClient::createAbsolutePointer() {
	if (absolutePointer_ || !seat_) {
		return;
	}
	eis_device* dev = eis_seat_new_device(seat_);
	if (!dev) {
		return;
	}
	eis_device_configure_type(dev, EIS_DEVICE_TYPE_VIRTUAL);
	eis_device_configure_name(dev, "pane-eis-pointer-absolute");
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_POINTER_ABSOLUTE);
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_BUTTON);
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_SCROLL);
	pointerOrigin_ = addOutputRegions(dev);
	eis_device_add(dev);
	eis_device_resume(dev);
	absolutePointer_ = dev;
}

void EisClient::createKeyboard() {
	if (keyboard_ || !seat_) {
		return;
	}
	eis_device* dev = eis_seat_new_device(seat_);
	if (!dev) {
		return;
	}
	eis_device_configure_type(dev, EIS_DEVICE_TYPE_VIRTUAL);
	eis_device_configure_name(dev, "pane-eis-keyboard");
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_KEYBOARD);
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_TEXT);
	attachKeymap(dev);
	eis_device_add(dev);
	eis_device_resume(dev);
	std::uint32_t depressed = 0;
	std::uint32_t latched = 0;
	std::uint32_t locked = 0;
	std::uint32_t group = 0;
	bridge_.currentModifiers(depressed, latched, locked, group);
	eis_device_keyboard_send_xkb_modifiers(
		dev, depressed, latched, locked, group);
	keyboard_ = dev;
}

void EisClient::createTouch() {
	if (touch_ || !seat_) {
		return;
	}
	eis_device* dev = eis_seat_new_device(seat_);
	if (!dev) {
		return;
	}
	eis_device_configure_type(dev, EIS_DEVICE_TYPE_VIRTUAL);
	eis_device_configure_name(dev, "pane-eis-touch");
	eis_device_configure_capability(dev, EIS_DEVICE_CAP_TOUCH);
	touchOrigin_ = addOutputRegions(dev);
	eis_device_add(dev);
	eis_device_resume(dev);
	touch_ = dev;
}

void EisClient::handleSeatBind(eis_event* event) {
	const bool allowPointer =
		(allowedDevices_ & RemoteDeviceType::Pointer) != 0U;
	const bool allowKeyboard =
		(allowedDevices_ & RemoteDeviceType::Keyboard) != 0U;
	const bool allowTouch = (allowedDevices_ & RemoteDeviceType::Touch) != 0U;

	const bool wantRel = allowPointer &&
		eis_event_seat_has_capability(event, EIS_DEVICE_CAP_POINTER);
	const bool wantAbs = allowPointer &&
		eis_event_seat_has_capability(event, EIS_DEVICE_CAP_POINTER_ABSOLUTE);
	const bool wantKey = allowKeyboard &&
		(eis_event_seat_has_capability(event, EIS_DEVICE_CAP_KEYBOARD) ||
			eis_event_seat_has_capability(event, EIS_DEVICE_CAP_TEXT));
	const bool wantTouch = allowTouch &&
		eis_event_seat_has_capability(event, EIS_DEVICE_CAP_TOUCH);

	if (wantRel) {
		createRelativePointer();
	} else {
		destroyDevice(relativePointer_);
	}
	if (wantAbs) {
		createAbsolutePointer();
	} else {
		destroyDevice(absolutePointer_);
	}
	if (wantKey) {
		createKeyboard();
	} else {
		destroyDevice(keyboard_);
	}
	if (wantTouch) {
		createTouch();
	} else {
		destroyDevice(touch_);
	}
}

void EisClient::handleDeviceClosed(eis_device* device) {
	if (device == relativePointer_) {
		destroyDevice(relativePointer_);
	} else if (device == absolutePointer_) {
		destroyDevice(absolutePointer_);
	} else if (device == keyboard_) {
		destroyDevice(keyboard_);
	} else if (device == touch_) {
		destroyDevice(touch_);
	}
}

void EisClient::handleEvent(eis_event* event) {
	// Device lifecycle events have no timestamp. Read it only for input.
	switch (eis_event_get_type(event)) {
	case EIS_EVENT_DEVICE_START_EMULATING:
		break;
	case EIS_EVENT_DEVICE_STOP_EMULATING:
		releaseAllInputs();
		break;
	case EIS_EVENT_POINTER_MOTION:
		if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
			bridge_.pointerMotion(eis_event_pointer_get_dx(event),
				eis_event_pointer_get_dy(event), eventTimeMsec(event));
			pendingPointerFrame_ = true;
		}
		break;
	case EIS_EVENT_POINTER_MOTION_ABSOLUTE:
		if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
			bridge_.pointerMotionAbsolute(
				eis_event_pointer_get_absolute_x(event) + pointerOrigin_.x,
				eis_event_pointer_get_absolute_y(event) + pointerOrigin_.y, eventTimeMsec(event));
			pendingPointerFrame_ = true;
		}
		break;
	case EIS_EVENT_BUTTON_BUTTON:
		if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
			const std::uint32_t button = eis_event_button_get_button(event);
			const bool pressed = eis_event_button_get_is_press(event);
			if (pressed) {
				pressedButtons_.insert(button);
			} else {
				pressedButtons_.erase(button);
			}
			bridge_.pointerButton(button, pressed, eventTimeMsec(event));
			pendingPointerFrame_ = true;
		}
		break;
	case EIS_EVENT_SCROLL_DELTA:
		if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
			bridge_.pointerAxis(eis_event_scroll_get_dx(event),
				eis_event_scroll_get_dy(event), 0, 0, eventTimeMsec(event));
			pendingPointerFrame_ = true;
		}
		break;
	case EIS_EVENT_SCROLL_DISCRETE:
		if ((allowedDevices_ & RemoteDeviceType::Pointer) != 0U) {
			const std::int32_t dx = eis_event_scroll_get_discrete_dx(event);
			const std::int32_t dy = eis_event_scroll_get_discrete_dy(event);
			// libei discrete values are in multiples of 120 per wheel detent.
			bridge_.pointerAxis(static_cast<double>(dx) * 15.0 / 120.0,
				static_cast<double>(dy) * 15.0 / 120.0, dx, dy, eventTimeMsec(event));
			pendingPointerFrame_ = true;
		}
		break;
	case EIS_EVENT_KEYBOARD_KEY:
		if ((allowedDevices_ & RemoteDeviceType::Keyboard) != 0U) {
			const std::uint32_t key = eis_event_keyboard_get_key(event);
			const bool pressed = eis_event_keyboard_get_key_is_press(event);
			if (pressed) {
				pressedKeys_.insert(key);
			} else {
				pressedKeys_.erase(key);
			}
			bridge_.keyboardKey(key, pressed, eventTimeMsec(event));
			pendingModifiersSync_ = true;
		}
		break;
	case EIS_EVENT_TEXT_KEYSYM:
		if ((allowedDevices_ & RemoteDeviceType::Keyboard) != 0U) {
			bridge_.keyboardKeysym(eis_event_text_get_keysym(event),
				eis_event_text_get_keysym_is_press(event), eventTimeMsec(event));
			pendingModifiersSync_ = true;
		}
		break;
	case EIS_EVENT_TOUCH_DOWN:
		if ((allowedDevices_ & RemoteDeviceType::Touch) != 0U) {
			const std::uint32_t id = eis_event_touch_get_id(event);
			bridge_.touchDown(sessionId_, id, eis_event_touch_get_x(event) + touchOrigin_.x,
				eis_event_touch_get_y(event) + touchOrigin_.y, eventTimeMsec(event));
			pendingTouchFrame_ = true;
		}
		break;
	case EIS_EVENT_TOUCH_MOTION:
		if ((allowedDevices_ & RemoteDeviceType::Touch) != 0U) {
			bridge_.touchMotion(sessionId_, eis_event_touch_get_id(event),
				eis_event_touch_get_x(event) + touchOrigin_.x,
				eis_event_touch_get_y(event) + touchOrigin_.y,
				eventTimeMsec(event));
			pendingTouchFrame_ = true;
		}
		break;
	case EIS_EVENT_TOUCH_UP:
		if ((allowedDevices_ & RemoteDeviceType::Touch) != 0U) {
			const std::uint32_t id = eis_event_touch_get_id(event);
			bridge_.touchUp(sessionId_,
				id, eis_event_touch_get_is_cancel(event), eventTimeMsec(event));
			pendingTouchFrame_ = true;
		}
		break;
	case EIS_EVENT_FRAME:
		if (pendingPointerFrame_) {
			bridge_.pointerFrame();
			pendingPointerFrame_ = false;
		}
		if (pendingTouchFrame_) {
			bridge_.touchFrame();
			pendingTouchFrame_ = false;
		}
		if (pendingModifiersSync_ && keyboard_) {
			std::uint32_t depressed = 0;
			std::uint32_t latched = 0;
			std::uint32_t locked = 0;
			std::uint32_t group = 0;
			bridge_.currentModifiers(depressed, latched, locked, group);
			eis_device_keyboard_send_xkb_modifiers(
				keyboard_, depressed, latched, locked, group);
			pendingModifiersSync_ = false;
		}
		break;
	default:
		break;
	}
}

void EisClient::releaseAllInputs() {
	const std::uint32_t now = EisInputBridge::nowMsec();
	if (!pressedButtons_.empty()) {
		const auto buttons = pressedButtons_;
		pressedButtons_.clear();
		for (std::uint32_t button : buttons) {
			bridge_.pointerButton(button, false, now);
		}
		bridge_.pointerFrame();
	}
	if (!pressedKeys_.empty()) {
		const auto keys = pressedKeys_;
		pressedKeys_.clear();
		for (std::uint32_t key : keys) {
			bridge_.keyboardKey(key, false, now);
		}
	}
	bridge_.cancelTouches(sessionId_);
	pendingPointerFrame_ = false;
	pendingTouchFrame_ = false;
	pendingModifiersSync_ = false;
}

} // namespace pane
