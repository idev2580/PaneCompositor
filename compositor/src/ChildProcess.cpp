// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ChildProcess.hpp"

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

ChildProcess::ChildProcess(Server& server, std::string label,
	std::string environmentOverride, std::string siblingName) noexcept
	: server_{server}, label_{std::move(label)},
	  environmentOverride_{std::move(environmentOverride)},
	  siblingName_{std::move(siblingName)} {}

bool ChildProcess::initialize() {
	childSignalSource_ = wl_event_loop_add_signal(server_.eventLoop(), SIGCHLD,
		&ChildProcess::handleChildSignal, this);
	return childSignalSource_ != nullptr;
}

ChildProcess::~ChildProcess() {
	stop();
	if (childSignalSource_) {
		wl_event_source_remove(childSignalSource_);
		childSignalSource_ = nullptr;
	}
}

std::string ChildProcess::executable() const {
	if (const char* overridePath = std::getenv(environmentOverride_.c_str())) {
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
			std::filesystem::path{selfPath}.parent_path() / siblingName_;
		if (::access(sibling.c_str(), X_OK) == 0) {
			return sibling.string();
		}
	}
	return siblingName_;
}

bool ChildProcess::start() {
	if (processId_ > 0) {
		return true;
	}
	const std::string program = executable();
	char* arguments[] = {const_cast<char*>(program.c_str()), nullptr};
	posix_spawnattr_t attributes{};
	int result = posix_spawnattr_init(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to prepare %s process: %s", label_.c_str(),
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
		wlr_log(WLR_ERROR, "Failed to configure %s process: %s",
			label_.c_str(), std::strerror(result));
		return false;
	}
	result = posix_spawnp(&processId_, program.c_str(), nullptr, &attributes,
		arguments, environ);
	posix_spawnattr_destroy(&attributes);
	if (result != 0) {
		processId_ = -1;
		wlr_log(WLR_ERROR, "Failed to start %s (%s): %s", label_.c_str(),
			program.c_str(), std::strerror(result));
		return false;
	}
	wlr_log(WLR_INFO, "Started %s (pid %ld)", label_.c_str(),
		static_cast<long>(processId_));
	stopping_ = false;
	return true;
}

void ChildProcess::stop() noexcept {
	if (processId_ <= 0) {
		return;
	}
	stopping_ = true;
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

int ChildProcess::handleChildSignal(int signalNumber, void* data) {
	static_cast<void>(signalNumber);
	auto& process = *static_cast<ChildProcess*>(data);
	if (process.processId_ <= 0) {
		return 0;
	}
	int status = 0;
	const pid_t result = ::waitpid(process.processId_, &status, WNOHANG);
	if (result == process.processId_) {
		if (process.stopping_) {
			wlr_log(WLR_INFO, "%s exited", process.label_.c_str());
		} else if (WIFEXITED(status)) {
			wlr_log(WLR_ERROR, "%s died unexpectedly (exit %d)",
				process.label_.c_str(), WEXITSTATUS(status));
		} else if (WIFSIGNALED(status)) {
			wlr_log(WLR_ERROR, "%s died unexpectedly (signal %d)",
				process.label_.c_str(), WTERMSIG(status));
		} else {
			wlr_log(WLR_ERROR, "%s died unexpectedly",
				process.label_.c_str());
		}
		process.processId_ = -1;
	}
	return 0;
}

} // namespace pane
