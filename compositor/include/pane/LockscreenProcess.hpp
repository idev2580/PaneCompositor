#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <sys/types.h>
#include <wayland-server-core.h>

struct wl_client;
struct wl_event_source;

namespace pane {

class Server;

// pane-lockscreen, the lock screen program (docs/design/LockScreen.md).
// Started when the session locks and exits by itself after unlocking.
//
// The compositor makes the Wayland connection itself (a socketpair handed
// over as WAYLAND_SOCKET), so it knows exactly which client is the lock
// screen: only that client may use ext-session-lock-v1. If the program
// dies while the session is still locked, it is started again.
class LockscreenProcess final {
public:
	static std::unique_ptr<LockscreenProcess> create(Server& server);
	~LockscreenProcess();

	LockscreenProcess(const LockscreenProcess&) = delete;
	LockscreenProcess& operator=(const LockscreenProcess&) = delete;

	// Starts the program unless it is already running.
	bool start();
	void stop() noexcept;
	// Starts the program again after a short delay if the session is
	// still locked then.
	void restartLater();
	[[nodiscard]] bool running() const noexcept { return processId_ > 0; }
	[[nodiscard]] wl_client* client() const noexcept { return client_; }

private:
	explicit LockscreenProcess(Server& server) noexcept;
	bool initialize();
	[[nodiscard]] std::string executable() const;
	void reap(bool killed) noexcept;
	void dropClient() noexcept;

	static int handleProcessExit(int fd, std::uint32_t mask, void* data);
	static int handleRestart(void* data);
	static void handleClientDestroy(wl_listener* listener, void* data);

	Server& server_;
	pid_t processId_{-1};
	int processFd_{-1};
	wl_event_source* exitSource_{};
	wl_event_source* restartSource_{};
	wl_client* client_{};
	wl_listener clientDestroy_{};
};

} // namespace pane
