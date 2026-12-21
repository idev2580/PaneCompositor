// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <list>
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

	// Starts the program unless it is already running for this lock. A
	// process left over from the previous lock (still shutting down after
	// unlocking) is killed and replaced.
	bool start();
	void stop() noexcept;
	// Starts the program again after a delay if the session is still
	// locked then. The delay doubles with each restart in a row (1 s up
	// to 30 s) and goes back to 1 s once a lock surface was shown.
	void restartLater();
	// The session was unlocked: the program should exit by itself now.
	// It is killed if it is still there after a grace period.
	void retire();
	// The program attached its lock object.
	void attached();
	// Its lock object went away while it keeps running.
	void detached();
	// A lock surface of it was mapped: it works, so the restart delay
	// starts again from 1 s.
	void working();
	[[nodiscard]] bool running() const noexcept { return processId_ > 0; }
	[[nodiscard]] wl_client* client() const noexcept { return client_; }

private:
	explicit LockscreenProcess(Server& server) noexcept;
	bool initialize();
	[[nodiscard]] std::string executable() const;
	struct Zombie {
		LockscreenProcess* owner{};
		pid_t pid{-1};
		int fd{-1};
		wl_event_source* source{};
	};
	void reap(bool killed) noexcept;
	// SIGKILL without waiting; collected later from its pidfd.
	void abandon() noexcept;
	static int handleZombieExit(int fd, std::uint32_t mask, void* data);
	void dropClient() noexcept;

	static int handleProcessExit(int fd, std::uint32_t mask, void* data);
	static int handleRestart(void* data);
	static int handleRetireTimeout(void* data);
	static int handleWatchdog(void* data);
	static void handleClientDestroy(wl_listener* listener, void* data);

	Server& server_;
	pid_t processId_{-1};
	int processFd_{-1};
	wl_event_source* exitSource_{};
	wl_event_source* restartSource_{};
	wl_event_source* retireSource_{};
	wl_event_source* watchdogSource_{};
	int restartDelayMs_{0};
	bool retiring_{false};
	std::list<std::unique_ptr<Zombie>> zombies_;
	wl_client* client_{};
	wl_listener clientDestroy_{};
};

} // namespace pane
