// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

struct eis;
struct wl_event_source;

namespace pane {

class EisClient;
class EisInputBridge;
class Server;

// Runs a freedesktop libeis Emulated Input Server on the compositor's Wayland
// event loop and manages authorized remote input sessions opened by
// pane-portal via org.pane.Compositor.RemoteInput.
class EisServer final {
public:
	using SessionClosedCallback = std::function<void(const std::string&)>;

	static std::unique_ptr<EisServer> create(Server& server);
	~EisServer();

	EisServer(const EisServer&) = delete;
	EisServer& operator=(const EisServer&) = delete;

	void setSessionClosedCallback(SessionClosedCallback callback) {
		onSessionClosed_ = std::move(callback);
	}

	// Opens a new EIS session for `devices` (RemoteDeviceType bitmask).
	// Returns a client socket fd (>= 0) to hand off to ConnectToEIS, or -1.
	int openSession(std::uint32_t devices, std::string& sessionId);
	bool closeSession(std::string_view sessionId);
	[[nodiscard]] bool hasSession(std::string_view sessionId,
		std::uint32_t requiredDevice) const noexcept;
	[[nodiscard]] EisInputBridge& bridge() noexcept { return *bridge_; }

private:
	struct PendingSession {
		std::string sessionId;
		std::uint32_t devices{};
	};

	explicit EisServer(Server& server);
	bool initialize();
	void dispatch();

	static int handleFdReadable(int fd, std::uint32_t mask, void* data);

	Server& server_;
	eis* eis_{};
	wl_event_source* fdSource_{};
	std::unique_ptr<EisInputBridge> bridge_;
	std::uint64_t nextSessionNumber_{1};
	std::deque<PendingSession> pendingSessions_;
	std::map<std::string, std::unique_ptr<EisClient>, std::less<>> clients_;
	// Also tracks sessions before their EIS client connects (for legacy Notify*).
	std::map<std::string, std::uint32_t, std::less<>> sessionDevices_;
	SessionClosedCallback onSessionClosed_;
};

} // namespace pane
