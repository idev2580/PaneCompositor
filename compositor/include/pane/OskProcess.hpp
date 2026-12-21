// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <wayland-server-core.h>

#include <memory>
#include <string>

#include <sys/types.h>

struct wl_client;
struct wl_event_source;

namespace pane {

class Server;

// Spawns and manages the trusted on-screen keyboard process (`pane-osk`) over
// a dedicated socketpair (WAYLAND_SOCKET), mirroring LockscreenProcess.
class OskProcess final {
public:
	static std::unique_ptr<OskProcess> create(Server& server);
	~OskProcess();

	OskProcess(const OskProcess&) = delete;
	OskProcess& operator=(const OskProcess&) = delete;

	bool start();
	void stop() noexcept;
	[[nodiscard]] wl_client* client() const noexcept { return client_; }
	[[nodiscard]] bool running() const noexcept { return processId_ > 0; }

private:
	explicit OskProcess(Server& server) noexcept;
	bool initialize();
	[[nodiscard]] std::string executable() const;
	void dropClient() noexcept;

	static int handleChildSignal(int signalNumber, void* data);
	static void handleClientDestroy(wl_listener* listener, void* data);

	Server& server_;
	wl_event_source* childSignalSource_{};
	wl_client* client_{};
	wl_listener clientDestroy_{};
	pid_t processId_{-1};
	bool stopping_{false};
};

} // namespace pane
