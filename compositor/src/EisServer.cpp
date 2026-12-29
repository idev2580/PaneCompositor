// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/EisServer.hpp"

#include "pane/EisClient.hpp"
#include "pane/EisInputBridge.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <libeis.h>
#include <wayland-server-core.h>

#include <cstring>

namespace pane {

EisServer::EisServer(Server& server)
	: server_{server}, bridge_{std::make_unique<EisInputBridge>(server)} {}

std::unique_ptr<EisServer> EisServer::create(Server& server) {
	auto instance = std::unique_ptr<EisServer>{new EisServer{server}};
	return instance->initialize() ? std::move(instance) : nullptr;
}

bool EisServer::initialize() {
	if (!bridge_->initialize()) {
		wlr_log(WLR_ERROR, "Failed to initialize EisInputBridge");
		return false;
	}
	eis_ = eis_new(this);
	if (!eis_) {
		wlr_log(WLR_ERROR, "eis_new failed");
		return false;
	}
	const int rc = eis_setup_backend_fd(eis_);
	if (rc < 0) {
		wlr_log(WLR_ERROR, "eis_setup_backend_fd failed: %s",
			std::strerror(-rc));
		return false;
	}
	const int fd = eis_get_fd(eis_);
	if (fd < 0) {
		wlr_log(WLR_ERROR, "eis_get_fd failed");
		return false;
	}
	fdSource_ = wl_event_loop_add_fd(server_.eventLoop(), fd,
		WL_EVENT_READABLE, &EisServer::handleFdReadable, this);
	if (!fdSource_) {
		wlr_log(WLR_ERROR, "Failed to watch EIS fd");
		return false;
	}
	wlr_log(WLR_INFO, "Initialized libeis Emulated Input Server");
	return true;
}

EisServer::~EisServer() {
	clients_.clear();
	pendingSessions_.clear();
	sessionDevices_.clear();
	if (fdSource_) {
		wl_event_source_remove(fdSource_);
		fdSource_ = nullptr;
	}
	if (eis_) {
		eis_unref(eis_);
		eis_ = nullptr;
	}
}

int EisServer::openSession(std::uint32_t devices, std::string& sessionId) {
	const std::uint32_t clean = remote_input::sanitizeDeviceMask(devices);
	if (clean == 0U || !eis_) {
		return -1;
	}
	const int clientFd = eis_backend_fd_add_client(eis_);
	if (clientFd < 0) {
		wlr_log(WLR_ERROR, "eis_backend_fd_add_client failed: %s",
			std::strerror(-clientFd));
		return -1;
	}
	sessionId = "eis-" + std::to_string(nextSessionNumber_++);
	pendingSessions_.push_back(PendingSession{sessionId, clean});
	sessionDevices_[sessionId] = clean;
	wlr_log(WLR_INFO, "Opened EIS session %s (devices=0x%x)",
		sessionId.c_str(), clean);
	return clientFd;
}

bool EisServer::closeSession(std::string_view sessionId) {
	// Legacy NotifyTouch* may have active contacts before a sender binds.
	bridge_->cancelTouches(sessionId);
	bool found = false;
	if (auto it = sessionDevices_.find(sessionId);
			it != sessionDevices_.end()) {
		sessionDevices_.erase(it);
		found = true;
	}
	for (auto it = pendingSessions_.begin(); it != pendingSessions_.end();) {
		if (it->sessionId == sessionId) {
			it = pendingSessions_.erase(it);
			found = true;
		} else {
			++it;
		}
	}
	if (auto it = clients_.find(sessionId); it != clients_.end()) {
		std::string closedId = it->first;
		it->second->disconnect();
		clients_.erase(it);
		found = true;
		if (onSessionClosed_) {
			onSessionClosed_(closedId);
		}
	} else if (found && onSessionClosed_) {
		onSessionClosed_(std::string{sessionId});
	}
	return found;
}

bool EisServer::hasSession(std::string_view sessionId,
	std::uint32_t requiredDevice) const noexcept {
	const auto it = sessionDevices_.find(sessionId);
	if (it == sessionDevices_.end()) {
		return false;
	}
	return (it->second & requiredDevice) == requiredDevice;
}

void EisServer::dispatch() {
	if (!eis_) {
		return;
	}
	eis_dispatch(eis_);
	while (eis_event* event = eis_get_event(eis_)) {
		const eis_event_type type = eis_event_get_type(event);
		eis_client* rawClient = eis_event_get_client(event);
		if (type == EIS_EVENT_CLIENT_CONNECT) {
			if (pendingSessions_.empty()) {
				wlr_log(WLR_INFO, "Rejecting unexpected EIS client");
				eis_client_disconnect(rawClient);
			} else {
				PendingSession pending = std::move(pendingSessions_.front());
				pendingSessions_.pop_front();
				auto client = std::make_unique<EisClient>(server_, *bridge_,
					pending.sessionId, pending.devices, rawClient);
				EisClient* ptr = client.get();
				clients_.emplace(pending.sessionId, std::move(client));
				ptr->connect();
			}
		} else if (rawClient) {
			auto* client =
				static_cast<EisClient*>(eis_client_get_user_data(rawClient));
			if (client) {
				if (type == EIS_EVENT_CLIENT_DISCONNECT) {
					const std::string closedId = client->sessionId();
					sessionDevices_.erase(closedId);
					clients_.erase(closedId);
					wlr_log(WLR_INFO, "EIS session %s disconnected",
						closedId.c_str());
					if (onSessionClosed_) {
						onSessionClosed_(closedId);
					}
				} else if (type == EIS_EVENT_SEAT_BIND) {
					client->handleSeatBind(event);
				} else if (type == EIS_EVENT_DEVICE_CLOSED) {
					client->handleDeviceClosed(eis_event_get_device(event));
				} else {
					client->handleEvent(event);
				}
			}
		}
		eis_event_unref(event);
	}
}

int EisServer::handleFdReadable(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	static_cast<EisServer*>(data)->dispatch();
	return 0;
}

} // namespace pane
