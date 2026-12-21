// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/GrimCapture.hpp"

#include "pane/ScreencopyAccess.hpp"
#include "pane/Wlroots.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <spawn.h>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include <wayland-server-core.h>

extern char** environ;

namespace pane {

namespace {

constexpr const char* grimProgram = "grim";
// The fd number grim finds its Wayland connection on (WAYLAND_SOCKET).
constexpr int childSocketFd = 3;

// Waits up to about one second for a killed child. A child stuck in an
// uninterruptible write is left behind rather than hanging the compositor.
void reapKilled(pid_t processId) noexcept {
	constexpr int attempts = 50;
	constexpr timespec interval{0, 20'000'000};
	for (int attempt = 0; attempt < attempts; ++attempt) {
		const pid_t result = ::waitpid(processId, nullptr, WNOHANG);
		if (result == processId || (result < 0 && errno != EINTR)) {
			return;
		}
		timespec remaining = interval;
		while (::nanosleep(&remaining, &remaining) < 0 && errno == EINTR) {
		}
	}
	wlr_log(WLR_ERROR, "grim (pid %ld) did not exit after SIGKILL",
		static_cast<long>(processId));
}

// The compositor environment with WAYLAND_SOCKET pointing at
// childSocketFd. libwayland's wl_display_connect(NULL) uses
// WAYLAND_SOCKET before WAYLAND_DISPLAY.
std::vector<std::string> childEnvironment() {
	constexpr std::string_view key = "WAYLAND_SOCKET=";
	std::vector<std::string> entries;
	for (char** entry = environ; entry && *entry; ++entry) {
		if (std::string_view{*entry}.substr(0, key.size()) != key) {
			entries.emplace_back(*entry);
		}
	}
	entries.push_back(std::string{key} + std::to_string(childSocketFd));
	return entries;
}

// posix_spawn with an empty signal mask (the compositor blocks SIGCHLD,
// SIGINT and SIGTERM for its event loop signal sources, and a child
// inherits that mask unless it is reset) and `socketFd` moved to
// childSocketFd. `socketFd` must not be childSocketFd itself: dup2 onto
// the same number would keep its close-on-exec flag.
pid_t spawnGrim(const std::filesystem::path& file, int socketFd) {
	const std::string target = file.string();
	char* arguments[] = {
		const_cast<char*>(grimProgram),
		const_cast<char*>("-t"),
		const_cast<char*>("png"),
		const_cast<char*>(target.c_str()),
		nullptr,
	};
	std::vector<std::string> environment = childEnvironment();
	std::vector<char*> environmentPointers;
	environmentPointers.reserve(environment.size() + 1);
	for (auto& entry : environment) {
		environmentPointers.push_back(entry.data());
	}
	environmentPointers.push_back(nullptr);

	posix_spawnattr_t attributes{};
	posix_spawn_file_actions_t fileActions{};
	int result = posix_spawnattr_init(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to prepare grim: %s", std::strerror(result));
		return -1;
	}
	result = posix_spawn_file_actions_init(&fileActions);
	if (result != 0) {
		posix_spawnattr_destroy(&attributes);
		wlr_log(WLR_ERROR, "Failed to prepare grim: %s", std::strerror(result));
		return -1;
	}
	sigset_t signalMask{};
	sigemptyset(&signalMask);
	result = posix_spawnattr_setsigmask(&attributes, &signalMask);
	if (result == 0) {
		result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
	}
	if (result == 0) {
		result = posix_spawn_file_actions_adddup2(
			&fileActions, socketFd, childSocketFd);
	}
	pid_t processId = -1;
	if (result == 0) {
		result = posix_spawnp(&processId, grimProgram, &fileActions,
			&attributes, arguments, environmentPointers.data());
	}
	posix_spawn_file_actions_destroy(&fileActions);
	posix_spawnattr_destroy(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to start grim: %s", std::strerror(result));
		return -1;
	}
	return processId;
}

// A socketpair for grim's Wayland connection: the server end becomes the
// trusted screencopy client, the other end is returned for grim (never
// numbered childSocketFd), or -1 on failure. Both ends are close-on-exec.
int connectGrimClient(ScreencopyAccess& access) {
	int sockets[2]{-1, -1};
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) < 0) {
		wlr_log(WLR_ERROR, "socketpair for grim failed: %s",
			std::strerror(errno));
		return -1;
	}
	int childEnd = sockets[1];
	if (childEnd == childSocketFd) {
		childEnd = ::fcntl(sockets[1], F_DUPFD_CLOEXEC, childSocketFd + 1);
		::close(sockets[1]);
		if (childEnd < 0) {
			::close(sockets[0]);
			return -1;
		}
	}
	if (!access.admit(sockets[0])) {
		::close(childEnd);
		return -1;
	}
	return childEnd;
}

} // namespace

GrimCapture::GrimCapture(ScreencopyAccess& access, pid_t processId,
	int processFd, Finished finished) noexcept
	: access_{access}, processId_{processId}, processFd_{processFd},
	  finished_{std::move(finished)} {}

std::unique_ptr<GrimCapture> GrimCapture::start(wl_event_loop* eventLoop,
	ScreencopyAccess& access, const std::filesystem::path& file,
	Finished finished) {
	const int childEnd = connectGrimClient(access);
	if (childEnd < 0) {
		return nullptr;
	}
	const pid_t processId = spawnGrim(file, childEnd);
	::close(childEnd);
	if (processId <= 0) {
		access.revoke();
		return nullptr;
	}
	// The child is not reaped by anyone else (the other SIGCHLD handlers
	// wait for their own pids), so the pid still names it here even if it
	// already exited. pidfd_open sets close-on-exec on the new fd.
	const long processFd = ::syscall(SYS_pidfd_open, processId, 0);
	if (processFd < 0) {
		wlr_log(WLR_ERROR, "pidfd_open for grim failed: %s",
			std::strerror(errno));
		::kill(processId, SIGKILL);
		reapKilled(processId);
		access.revoke();
		return nullptr;
	}
	auto capture = std::unique_ptr<GrimCapture>{new GrimCapture{access,
		processId, static_cast<int>(processFd), std::move(finished)}};
	capture->exitSource_ = wl_event_loop_add_fd(eventLoop, capture->processFd_,
		WL_EVENT_READABLE, &GrimCapture::handleProcessExit, capture.get());
	capture->timeoutSource_ = wl_event_loop_add_timer(
		eventLoop, &GrimCapture::handleTimeout, capture.get());
	if (!capture->exitSource_ || !capture->timeoutSource_ ||
		wl_event_source_timer_update(capture->timeoutSource_, timeoutMs) < 0) {
		wlr_log(WLR_ERROR, "Failed to watch grim (pid %ld)",
			static_cast<long>(processId));
		return nullptr;
	}
	wlr_log(WLR_INFO, "Started grim (pid %ld) for %s",
		static_cast<long>(processId), file.c_str());
	return capture;
}

GrimCapture::~GrimCapture() {
	if (exitSource_) {
		wl_event_source_remove(exitSource_);
		exitSource_ = nullptr;
	}
	if (timeoutSource_) {
		wl_event_source_remove(timeoutSource_);
		timeoutSource_ = nullptr;
	}
	if (processId_ > 0) {
		::kill(processId_, SIGKILL);
		reapKilled(processId_);
		processId_ = -1;
	}
	if (processFd_ >= 0) {
		::close(processFd_);
		processFd_ = -1;
	}
	access_.revoke();
}

int GrimCapture::handleTimeout(void* data) {
	auto& self = *static_cast<GrimCapture*>(data);
	if (self.processId_ > 0) {
		wlr_log(WLR_ERROR, "grim (pid %ld) ran over %d ms, killing it",
			static_cast<long>(self.processId_), timeoutMs);
		// The pidfd watch then reaps it and reports the failure.
		::kill(self.processId_, SIGKILL);
	}
	return 0;
}

int GrimCapture::handleProcessExit(int fd, std::uint32_t mask, void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	auto& self = *static_cast<GrimCapture*>(data);
	int status = 0;
	pid_t result = -1;
	do {
		result = ::waitpid(self.processId_, &status, WNOHANG);
	} while (result < 0 && errno == EINTR);
	if (result == 0) {
		// Readable only once the process exited; keep waiting otherwise.
		return 0;
	}
	bool saved = false;
	if (result == self.processId_) {
		if (WIFEXITED(status)) {
			saved = WEXITSTATUS(status) == 0;
			if (!saved) {
				wlr_log(WLR_ERROR, "grim exited with code %d",
					WEXITSTATUS(status));
			}
		} else if (WIFSIGNALED(status)) {
			wlr_log(WLR_ERROR, "grim was killed by signal %d",
				WTERMSIG(status));
		}
	} else {
		wlr_log(WLR_ERROR, "Could not reap grim (pid %ld): %s",
			static_cast<long>(self.processId_), std::strerror(errno));
	}
	self.processId_ = -1;
	wl_event_source_remove(self.exitSource_);
	self.exitSource_ = nullptr;
	wl_event_source_remove(self.timeoutSource_);
	self.timeoutSource_ = nullptr;
	::close(self.processFd_);
	self.processFd_ = -1;
	self.access_.revoke();
	// The callback may destroy this object: nothing touches `self` after.
	const Finished finished = std::move(self.finished_);
	if (finished) {
		finished(saved);
	}
	return 0;
}

} // namespace pane
