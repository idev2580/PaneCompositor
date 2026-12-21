// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <set>
#include <string>

struct eis_client;
struct eis_device;
struct eis_event;
struct eis_seat;

namespace pane {

class EisInputBridge;
class Server;

// Tracks one authorized EIS sender client: its allowed RemoteDesktop device
// bitmask, its EIS seat/devices, and any currently pressed keys/buttons/touches
// so they can always be released cleanly when the session stops.
class EisClient final {
public:
	EisClient(Server& server, EisInputBridge& bridge, std::string sessionId,
		std::uint32_t allowedDevices, eis_client* client);
	~EisClient();

	EisClient(const EisClient&) = delete;
	EisClient& operator=(const EisClient&) = delete;

	[[nodiscard]] const std::string& sessionId() const noexcept {
		return sessionId_;
	}
	[[nodiscard]] std::uint32_t allowedDevices() const noexcept {
		return allowedDevices_;
	}
	[[nodiscard]] eis_client* handle() const noexcept { return client_; }

	void connect();
	void disconnect();
	void handleSeatBind(eis_event* event);
	void handleDeviceClosed(eis_device* device);
	void handleEvent(eis_event* event);
	void releaseAllInputs();

private:
	// EIS offsets are unsigned. Remember each device's layout origin.
	struct Origin { int x{}; int y{}; };
	Origin pointerOrigin_;
	Origin touchOrigin_;
	Origin addOutputRegions(eis_device* device);
	void attachKeymap(eis_device* device);
	void createRelativePointer();
	void createAbsolutePointer();
	void createKeyboard();
	void createTouch();
	void destroyDevice(eis_device*& device);

	Server& server_;
	EisInputBridge& bridge_;
	std::string sessionId_;
	std::uint32_t allowedDevices_{};
	eis_client* client_{};
	eis_seat* seat_{};
	eis_device* relativePointer_{};
	eis_device* absolutePointer_{};
	eis_device* keyboard_{};
	eis_device* touch_{};
	bool pendingPointerFrame_{};
	bool pendingTouchFrame_{};
	bool pendingModifiersSync_{};
	std::set<std::uint32_t> pressedButtons_;
	std::set<std::uint32_t> pressedKeys_;
	std::set<std::uint32_t> activeTouches_;
};

} // namespace pane
