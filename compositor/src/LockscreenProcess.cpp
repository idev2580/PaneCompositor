#include "pane/LockscreenProcess.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <spawn.h>
#include <string_view>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace pane {
namespace {

constexpr const char* programName = "pane-lockscreen";
// Honoured only in a PANE_TEST_INPUT=1 test session: in a real session the
// program that receives the typed password must not come from the
// environment.
constexpr const char* overrideVariable = "PANE_LOCKSCREEN_EXECUTABLE";
// The fd number pane-lockscreen finds its Wayland connection on.
constexpr int childSocketFd = 3;
// Wait before starting a program that died while locked again, so a
// program that crashes at once does not spin; doubled up to the maximum.
constexpr int firstRestartDelayMs = 1000;
constexpr int maxRestartDelayMs = 30000;
// After unlocking, the program has this long to exit by itself.
constexpr int retireGraceMs = 3000;
// A started program that has not attached a lock object by then is hung.
constexpr int watchdogMs = 10000;

// The compositor environment with WAYLAND_SOCKET set. libwayland's
// wl_display_connect uses WAYLAND_SOCKET before any socket name and
// unsets it, so programs the lock screen starts do not inherit it.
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

} // namespace

LockscreenProcess::LockscreenProcess(Server& server) noexcept
	: server_{server} {
	clientDestroy_.notify = &LockscreenProcess::handleClientDestroy;
	wl_list_init(&clientDestroy_.link);
}

std::unique_ptr<LockscreenProcess> LockscreenProcess::create(Server& server) {
	auto process =
		std::unique_ptr<LockscreenProcess>{new LockscreenProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

bool LockscreenProcess::initialize() {
	restartSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&LockscreenProcess::handleRestart, this);
	retireSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&LockscreenProcess::handleRetireTimeout, this);
	watchdogSource_ = wl_event_loop_add_timer(server_.eventLoop(),
		&LockscreenProcess::handleWatchdog, this);
	return restartSource_ && retireSource_ && watchdogSource_;
}

LockscreenProcess::~LockscreenProcess() {
	stop();
	for (wl_event_source** source :
			{&restartSource_, &retireSource_, &watchdogSource_}) {
		if (*source) {
			wl_event_source_remove(*source);
			*source = nullptr;
		}
	}
	wl_list_remove(&clientDestroy_.link);
	wl_list_init(&clientDestroy_.link);
}

std::string LockscreenProcess::executable() const {
	const char* testFlag = std::getenv("PANE_TEST_INPUT");
	if (testFlag && std::strcmp(testFlag, "1") == 0) {
		if (const char* overridePath = std::getenv(overrideVariable)) {
			if (*overridePath == '/') {
				return overridePath;
			}
		}
	}
	char selfPath[4096]{};
	const ssize_t length =
		::readlink("/proc/self/exe", selfPath, sizeof(selfPath) - 1);
	if (length > 0) {
		selfPath[length] = '\0';
		const auto sibling =
			std::filesystem::path{selfPath}.parent_path() / programName;
		if (::access(sibling.c_str(), X_OK) == 0) {
			return sibling.string();
		}
	}
	// Never a PATH lookup: a program planted in ~/.local/bin would get
	// the lock protocol and the typed password.
	return std::string{PANE_INSTALL_BINDIR} + "/" + programName;
}

bool LockscreenProcess::start() {
	if (processId_ > 0) {
		if (!retiring_) {
			return true;
		}
		wlr_log(WLR_INFO, "Replacing the %s of the previous lock",
			programName);
		reap(true);
	}
	retiring_ = false;
	wl_event_source_timer_update(retireSource_, 0);
	int sockets[2]{-1, -1};
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) < 0) {
		wlr_log(WLR_ERROR, "socketpair for %s failed: %s", programName,
			std::strerror(errno));
		return false;
	}
	int childEnd = sockets[1];
	if (childEnd == childSocketFd) {
		// dup2 onto the same number would keep close-on-exec.
		childEnd = ::fcntl(sockets[1], F_DUPFD_CLOEXEC, childSocketFd + 1);
		::close(sockets[1]);
		if (childEnd < 0) {
			::close(sockets[0]);
			return false;
		}
	}
	client_ = wl_client_create(server_.display(), sockets[0]);
	if (!client_) {
		wlr_log(WLR_ERROR, "Failed to create the %s client: %s", programName,
			std::strerror(errno));
		::close(sockets[0]);
		::close(childEnd);
		return false;
	}
	wl_list_remove(&clientDestroy_.link);
	wl_client_add_destroy_listener(client_, &clientDestroy_);

	const std::string program = executable();
	char* arguments[] = {const_cast<char*>(program.c_str()), nullptr};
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
	if (result == 0) {
		result = posix_spawn_file_actions_init(&fileActions);
		if (result != 0) {
			posix_spawnattr_destroy(&attributes);
		}
	}
	pid_t processId = -1;
	if (result == 0) {
		// The compositor blocks the signals of its event loop signal
		// sources; a child would inherit that mask.
		sigset_t signalMask{};
		sigemptyset(&signalMask);
		result = posix_spawnattr_setsigmask(&attributes, &signalMask);
		if (result == 0) {
			result = posix_spawnattr_setflags(&attributes,
				POSIX_SPAWN_SETSIGMASK);
		}
		if (result == 0) {
			result = posix_spawn_file_actions_adddup2(&fileActions, childEnd,
				childSocketFd);
		}
		if (result == 0) {
			result = posix_spawn(&processId, program.c_str(), &fileActions,
				&attributes, arguments, environmentPointers.data());
		}
		posix_spawn_file_actions_destroy(&fileActions);
		posix_spawnattr_destroy(&attributes);
	}
	::close(childEnd);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to start %s (%s): %s", programName,
			program.c_str(), std::strerror(result));
		dropClient();
		return false;
	}
	processId_ = processId;
	// Nobody else reaps this pid (the other SIGCHLD handlers wait for their
	// own pids), so it still names the child even if it already exited.
	const long processFd = ::syscall(SYS_pidfd_open, processId_, 0);
	if (processFd < 0) {
		wlr_log(WLR_ERROR, "pidfd_open for %s failed: %s", programName,
			std::strerror(errno));
		reap(true);
		return false;
	}
	processFd_ = static_cast<int>(processFd);
	exitSource_ = wl_event_loop_add_fd(server_.eventLoop(), processFd_,
		WL_EVENT_READABLE, &LockscreenProcess::handleProcessExit, this);
	if (!exitSource_) {
		reap(true);
		return false;
	}
	wlr_log(WLR_INFO, "Started %s (pid %ld)", programName,
		static_cast<long>(processId_));
	wl_event_source_timer_update(watchdogSource_, watchdogMs);
	return true;
}

void LockscreenProcess::stop() noexcept {
	wl_event_source_timer_update(restartSource_, 0);
	wl_event_source_timer_update(retireSource_, 0);
	wl_event_source_timer_update(watchdogSource_, 0);
	retiring_ = false;
	if (processId_ > 0) {
		reap(true);
	}
}

void LockscreenProcess::reap(bool killed) noexcept {
	if (exitSource_) {
		wl_event_source_remove(exitSource_);
		exitSource_ = nullptr;
	}
	if (processFd_ >= 0) {
		::close(processFd_);
		processFd_ = -1;
	}
	if (processId_ > 0) {
		if (killed) {
			::kill(processId_, SIGKILL);
		}
		int status = 0;
		pid_t result = -1;
		do {
			result = ::waitpid(processId_, &status, 0);
		} while (result < 0 && errno == EINTR);
		if (!killed && result == processId_) {
			if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
				wlr_log(WLR_INFO, "%s exited", programName);
			} else if (WIFSIGNALED(status)) {
				wlr_log(WLR_ERROR, "%s died (signal %d)", programName,
					WTERMSIG(status));
			} else if (WIFEXITED(status)) {
				wlr_log(WLR_ERROR, "%s exited with code %d", programName,
					WEXITSTATUS(status));
			}
		}
		processId_ = -1;
	}
	dropClient();
}

void LockscreenProcess::dropClient() noexcept {
	if (client_) {
		wl_client* client = client_;
		// The destroy listener clears client_.
		wl_client_destroy(client);
	}
}

int LockscreenProcess::handleProcessExit(int fd, std::uint32_t mask,
	void* data) {
	static_cast<void>(fd);
	static_cast<void>(mask);
	auto& self = *static_cast<LockscreenProcess*>(data);
	const bool wasRetiring = self.retiring_;
	self.retiring_ = false;
	wl_event_source_timer_update(self.retireSource_, 0);
	wl_event_source_timer_update(self.watchdogSource_, 0);
	self.reap(false);
	if (wasRetiring) {
		return 0;
	}
	// Restarts the program through restartLater() if still locked.
	self.server_.lockscreenExited();
	return 0;
}

void LockscreenProcess::restartLater() {
	restartDelayMs_ = restartDelayMs_ == 0 ? firstRestartDelayMs
		: std::min(restartDelayMs_ * 2, maxRestartDelayMs);
	wlr_log(WLR_INFO, "Starting %s again in %d ms", programName,
		restartDelayMs_);
	wl_event_source_timer_update(restartSource_, restartDelayMs_);
}

void LockscreenProcess::retire() {
	wl_event_source_timer_update(restartSource_, 0);
	wl_event_source_timer_update(watchdogSource_, 0);
	restartDelayMs_ = 0;
	if (processId_ > 0) {
		retiring_ = true;
		wl_event_source_timer_update(retireSource_, retireGraceMs);
	}
}

void LockscreenProcess::attached() {
	wl_event_source_timer_update(watchdogSource_, 0);
	restartDelayMs_ = 0;
}

int LockscreenProcess::handleRestart(void* data) {
	auto& self = *static_cast<LockscreenProcess*>(data);
	if (self.server_.sessionLocked() && !self.start()) {
		self.restartLater();
	}
	return 0;
}

int LockscreenProcess::handleRetireTimeout(void* data) {
	auto& self = *static_cast<LockscreenProcess*>(data);
	if (self.retiring_ && self.processId_ > 0) {
		wlr_log(WLR_ERROR, "%s did not exit after unlocking; killing it",
			programName);
		self.reap(true);
	}
	self.retiring_ = false;
	return 0;
}

int LockscreenProcess::handleWatchdog(void* data) {
	auto& self = *static_cast<LockscreenProcess*>(data);
	if (self.processId_ > 0 && !self.retiring_ &&
			self.server_.sessionLocked()) {
		wlr_log(WLR_ERROR, "%s did not put up a lock screen in time; "
			"restarting it", programName);
		self.reap(true);
		self.server_.lockscreenExited();
	}
	return 0;
}

void LockscreenProcess::handleClientDestroy(wl_listener* listener,
	void* data) {
	static_cast<void>(data);
	LockscreenProcess* self = wl_container_of(listener, self, clientDestroy_);
	wl_list_remove(&self->clientDestroy_.link);
	wl_list_init(&self->clientDestroy_.link);
	self->client_ = nullptr;
}

} // namespace pane
