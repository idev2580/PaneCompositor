#include "pane/GrimCapture.hpp"

#include "pane/Wlroots.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <spawn.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <wayland-server-core.h>

extern char** environ;

namespace pane {

namespace {

constexpr const char* grimProgram = "grim";

void reap(pid_t processId) noexcept {
	while (::waitpid(processId, nullptr, 0) < 0 && errno == EINTR) {
	}
}

// posix_spawn with an empty signal mask: the compositor blocks SIGCHLD,
// SIGINT and SIGTERM for its event loop signal sources, and a child
// inherits that mask unless it is reset.
pid_t spawnGrim(const std::filesystem::path& file) {
	const std::string target = file.string();
	char* arguments[] = {
		const_cast<char*>(grimProgram),
		const_cast<char*>("-t"),
		const_cast<char*>("png"),
		const_cast<char*>(target.c_str()),
		nullptr,
	};
	posix_spawnattr_t attributes{};
	int result = posix_spawnattr_init(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to prepare grim: %s", std::strerror(result));
		return -1;
	}
	sigset_t signalMask{};
	sigemptyset(&signalMask);
	result = posix_spawnattr_setsigmask(&attributes, &signalMask);
	if (result == 0) {
		result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
	}
	pid_t processId = -1;
	if (result == 0) {
		result = posix_spawnp(&processId, grimProgram, nullptr, &attributes,
			arguments, environ);
	}
	posix_spawnattr_destroy(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to start grim: %s", std::strerror(result));
		return -1;
	}
	return processId;
}

} // namespace

GrimCapture::GrimCapture(
	pid_t processId, int processFd, Finished finished) noexcept
	: processId_{processId}, processFd_{processFd},
	  finished_{std::move(finished)} {}

std::unique_ptr<GrimCapture> GrimCapture::start(wl_event_loop* eventLoop,
	const std::filesystem::path& file, Finished finished) {
	const pid_t processId = spawnGrim(file);
	if (processId <= 0) {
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
		reap(processId);
		return nullptr;
	}
	auto capture = std::unique_ptr<GrimCapture>{new GrimCapture{
		processId, static_cast<int>(processFd), std::move(finished)}};
	capture->exitSource_ = wl_event_loop_add_fd(eventLoop, capture->processFd_,
		WL_EVENT_READABLE, &GrimCapture::handleProcessExit, capture.get());
	if (!capture->exitSource_) {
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
	if (processId_ > 0) {
		::kill(processId_, SIGKILL);
		reap(processId_);
		processId_ = -1;
	}
	if (processFd_ >= 0) {
		::close(processFd_);
		processFd_ = -1;
	}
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
	::close(self.processFd_);
	self.processFd_ = -1;
	// The callback may destroy this object: nothing touches `self` after.
	const Finished finished = std::move(self.finished_);
	if (finished) {
		finished(saved);
	}
	return 0;
}

} // namespace pane
