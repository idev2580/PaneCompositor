// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputMethodProcess.hpp"

#include "pane/DesktopExec.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <vector>

extern char** environ;

namespace pane {

InputMethodProcess::InputMethodProcess(Server& server) noexcept
	: server_{server} {}

std::unique_ptr<InputMethodProcess> InputMethodProcess::create(Server& server) {
	auto process =
		std::unique_ptr<InputMethodProcess>{new InputMethodProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

bool InputMethodProcess::initialize() {
	childSignalSource_ = wl_event_loop_add_signal(server_.eventLoop(), SIGCHLD,
		&InputMethodProcess::handleChildSignal, this);
	return childSignalSource_ != nullptr;
}

InputMethodProcess::~InputMethodProcess() {
	stop();
	if (childSignalSource_) {
		wl_event_source_remove(childSignalSource_);
		childSignalSource_ = nullptr;
	}
}

bool InputMethodProcess::setDesktopFile(const std::string& desktopPath) {
	if (desktopPath.empty()) {
		stop();
		desktopPath_.clear();
		return true;
	}
	if (desktopPath == desktopPath_ && processId_ > 0) {
		return true;
	}
	const auto parsed = parseVirtualKeyboardDesktopFile(desktopPath);
	if (!parsed) {
		wlr_log(WLR_ERROR,
			"Invalid virtual keyboard desktop entry: %s", desktopPath.c_str());
		return false;
	}
	stop();
	desktopPath_.clear();

	std::vector<char*> argv;
	argv.reserve(parsed->size() + 1);
	for (const auto& arg : *parsed) {
		argv.push_back(const_cast<char*>(arg.c_str()));
	}
	argv.push_back(nullptr);

	posix_spawnattr_t attributes{};
	int result = posix_spawnattr_init(&attributes);
	if (result != 0) {
		wlr_log(WLR_ERROR, "Failed to prepare input method process: %s",
			std::strerror(result));
		return false;
	}
	sigset_t signalMask{};
	sigemptyset(&signalMask);
	result = posix_spawnattr_setsigmask(&attributes, &signalMask);
	if (result == 0) {
		result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
	}
	if (result != 0) {
		posix_spawnattr_destroy(&attributes);
		wlr_log(WLR_ERROR, "Failed to configure input method process: %s",
			std::strerror(result));
		return false;
	}
	result = posix_spawnp(&processId_, argv[0], nullptr, &attributes,
		argv.data(), environ);
	posix_spawnattr_destroy(&attributes);
	if (result != 0) {
		processId_ = -1;
		wlr_log(WLR_ERROR, "Failed to start input method %s (%s): %s",
			desktopPath.c_str(), argv[0], std::strerror(result));
		return false;
	}
	desktopPath_ = desktopPath;
	stopping_ = false;
	wlr_log(WLR_INFO, "Started input method %s (pid %ld)",
		desktopPath_.c_str(), static_cast<long>(processId_));
	return true;
}

void InputMethodProcess::stop() noexcept {
	if (processId_ <= 0) {
		return;
	}
	stopping_ = true;
	wlr_log(WLR_INFO, "Stopping input method (pid %ld)", static_cast<long>(processId_));
	::kill(processId_, SIGTERM);
	constexpr int attempts = 50;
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
	wlr_log(WLR_ERROR, "Input method pid %ld did not exit after SIGTERM, "
		"waiting for SIGKILL", static_cast<long>(processId_));
	::kill(processId_, SIGKILL);
	while (::waitpid(processId_, nullptr, 0) < 0 && errno == EINTR) {
	}
	processId_ = -1;
}

int InputMethodProcess::handleChildSignal(int signalNumber, void* data) {
	static_cast<void>(signalNumber);
	auto& process = *static_cast<InputMethodProcess*>(data);
	if (process.processId_ <= 0) {
		return 0;
	}
	int status = 0;
	const pid_t result = ::waitpid(process.processId_, &status, WNOHANG);
	if (result == process.processId_) {
		if (process.stopping_ || (WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
			wlr_log(WLR_INFO, "Input method process exited (%s)",
				process.desktopPath_.c_str());
		} else if (WIFEXITED(status)) {
			wlr_log(WLR_ERROR, "Input method exited with code %d (%s)",
				WEXITSTATUS(status), process.desktopPath_.c_str());
		} else if (WIFSIGNALED(status)) {
			wlr_log(WLR_ERROR, "Input method terminated by signal %d (%s)",
				WTERMSIG(status), process.desktopPath_.c_str());
		}
		process.processId_ = -1;
	}
	return 0;
}

} // namespace pane
