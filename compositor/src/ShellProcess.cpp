#include "pane/ShellProcess.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

namespace pane {

ShellProcess::ShellProcess(Server& server) noexcept : server_{server} {}

std::unique_ptr<ShellProcess> ShellProcess::create(Server& server) {
	auto process = std::unique_ptr<ShellProcess>{new ShellProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

bool ShellProcess::initialize() {
	childSignalSource_ = wl_event_loop_add_signal(server_.eventLoop(), SIGCHLD,
		&ShellProcess::handleChildSignal, this);
	return childSignalSource_ != nullptr;
}

ShellProcess::~ShellProcess() {
	stop();
	if (childSignalSource_) {
		wl_event_source_remove(childSignalSource_);
		childSignalSource_ = nullptr;
	}
}

std::string ShellProcess::executable() {
	if (const char* overridePath = std::getenv("PANE_SHELL_EXECUTABLE")) {
		if (*overridePath != '\0') {
			return overridePath;
		}
	}

	char selfPath[4096]{};
	const ssize_t length = ::readlink("/proc/self/exe", selfPath,
		sizeof(selfPath) - 1);
	if (length > 0) {
		selfPath[length] = '\0';
		const auto sibling =
			std::filesystem::path{selfPath}.parent_path() / "pane-shell";
		if (::access(sibling.c_str(), X_OK) == 0) {
			return sibling.string();
		}
	}
	return "pane-shell";
}

bool ShellProcess::start() {
	if (processId_ > 0) {
		return true;
	}
	const std::string program = executable();
	char* arguments[] = {const_cast<char*>(program.c_str()), nullptr};
	posix_spawnattr_t attributes{};
	int result = posix_spawnattr_init(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to prepare Pane Shell process: %s",
			std::strerror(result));
		return false;
	}
	sigset_t signalMask{};
	sigemptyset(&signalMask);
	result = posix_spawnattr_setsigmask(&attributes, &signalMask);
	if (result == 0) {
		result = posix_spawnattr_setflags(&attributes,
			POSIX_SPAWN_SETSIGMASK);
	}
	if (result != 0) {
		posix_spawnattr_destroy(&attributes);
		wlr_log(WLR_ERROR, "Failed to configure Pane Shell process: %s",
			std::strerror(result));
		return false;
	}
	result = posix_spawnp(&processId_, program.c_str(), nullptr, &attributes,
		arguments, environ);
	posix_spawnattr_destroy(&attributes);
	if (result != 0) {
		processId_ = -1;
		wlr_log(WLR_ERROR, "Failed to start Pane Shell (%s): %s",
			program.c_str(), std::strerror(result));
		return false;
	}
	wlr_log(WLR_INFO, "Started Pane Shell (pid %ld)",
		static_cast<long>(processId_));
	return true;
}

void ShellProcess::stop() noexcept {
	if (processId_ <= 0) {
		return;
	}
	::kill(processId_, SIGTERM);
	constexpr int attempts = 100;
	constexpr timespec interval{0, 20'000'000};
	for (int attempt = 0; attempt < attempts; ++attempt) {
		const pid_t result = ::waitpid(processId_, nullptr, WNOHANG);
		if (result == processId_ || (result < 0 && errno == ECHILD)) {
			processId_ = -1;
			return;
		}
		timespec remaining = interval;
		while (::nanosleep(&remaining, &remaining) < 0 && errno == EINTR) {
		}
	}
	::kill(processId_, SIGKILL);
	while (::waitpid(processId_, nullptr, 0) < 0 && errno == EINTR) {
	}
	processId_ = -1;
}

int ShellProcess::handleChildSignal(int signalNumber, void* data) {
	static_cast<void>(signalNumber);
	auto& process = *static_cast<ShellProcess*>(data);
	if (process.processId_ <= 0) {
		return 0;
	}
	int status = 0;
	const pid_t result = ::waitpid(process.processId_, &status, WNOHANG);
	if (result == process.processId_) {
		wlr_log(WLR_INFO, "Pane Shell exited");
		process.processId_ = -1;
	}
	return 0;
}

} // namespace pane
