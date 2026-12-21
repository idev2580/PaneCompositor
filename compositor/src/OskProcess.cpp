// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/OskProcess.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <spawn.h>
#include <string_view>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace pane {
namespace {

constexpr const char* programName = "pane-osk";
constexpr const char* envOverride = "PANE_OSK_EXECUTABLE";
constexpr int childSocketFd = 3;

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

OskProcess::OskProcess(Server& server) noexcept : server_{server} {
	clientDestroy_.notify = &OskProcess::handleClientDestroy;
	wl_list_init(&clientDestroy_.link);
}

std::unique_ptr<OskProcess> OskProcess::create(Server& server) {
	auto process = std::unique_ptr<OskProcess>{new OskProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

bool OskProcess::initialize() {
	childSignalSource_ = wl_event_loop_add_signal(server_.eventLoop(), SIGCHLD,
		&OskProcess::handleChildSignal, this);
	return childSignalSource_ != nullptr;
}

OskProcess::~OskProcess() {
	stop();
	if (childSignalSource_) {
		wl_event_source_remove(childSignalSource_);
		childSignalSource_ = nullptr;
	}
	wl_list_remove(&clientDestroy_.link);
	wl_list_init(&clientDestroy_.link);
}

std::string OskProcess::executable() const {
	if (const char* overridePath = std::getenv(envOverride);
		overridePath && *overridePath != '\0') {
		return overridePath;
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
	const std::string installed =
		std::string{PANE_INSTALL_BINDIR} + "/" + programName;
	if (::access(installed.c_str(), X_OK) == 0) {
		return installed;
	}
	return programName;
}

bool OskProcess::start() {
	if (processId_ > 0) {
		return true;
	}
	int sockets[2]{-1, -1};
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) < 0) {
		wlr_log(WLR_ERROR, "socketpair for %s failed: %s", programName,
			std::strerror(errno));
		return false;
	}
	int childEnd = sockets[1];
	if (childEnd == childSocketFd) {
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
	std::vector<char*> envPtrs;
	envPtrs.reserve(environment.size() + 1);
	for (auto& entry : environment) {
		envPtrs.push_back(entry.data());
	}
	envPtrs.push_back(nullptr);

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
		sigset_t signalMask{};
		sigemptyset(&signalMask);
		result = posix_spawnattr_setsigmask(&attributes, &signalMask);
		if (result == 0) {
			result = posix_spawnattr_setflags(
				&attributes, POSIX_SPAWN_SETSIGMASK);
		}
		if (result == 0) {
			result = posix_spawn_file_actions_adddup2(
				&fileActions, childEnd, childSocketFd);
		}
		if (result == 0) {
			result = posix_spawnp(&processId, program.c_str(), &fileActions,
				&attributes, arguments, envPtrs.data());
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
	stopping_ = false;
	wlr_log(WLR_INFO, "Started %s (pid %ld)", programName,
		static_cast<long>(processId_));
	return true;
}

void OskProcess::stop() noexcept {
	if (processId_ > 0) {
		stopping_ = true;
		::kill(processId_, SIGTERM);
		constexpr int attempts = 50;
		constexpr timespec interval{0, 20'000'000};
		for (int attempt = 0; attempt < attempts; ++attempt) {
			const pid_t result = ::waitpid(processId_, nullptr, WNOHANG);
			if (result == processId_ || (result < 0 && errno == ECHILD)) {
				processId_ = -1;
				break;
			}
			timespec remaining = interval;
			while (::nanosleep(&remaining, &remaining) < 0 && errno == EINTR) {
			}
		}
		if (processId_ > 0) {
			::kill(processId_, SIGKILL);
			while (::waitpid(processId_, nullptr, 0) < 0 && errno == EINTR) {
			}
			processId_ = -1;
		}
	}
	dropClient();
}

void OskProcess::dropClient() noexcept {
	if (client_) {
		wl_client_destroy(client_);
	}
}

int OskProcess::handleChildSignal(int signalNumber, void* data) {
	static_cast<void>(signalNumber);
	auto& self = *static_cast<OskProcess*>(data);
	if (self.processId_ <= 0) {
		return 0;
	}
	int status = 0;
	const pid_t result = ::waitpid(self.processId_, &status, WNOHANG);
	if (result == self.processId_) {
		if (self.stopping_) {
			wlr_log(WLR_INFO, "%s exited", programName);
		} else if (WIFEXITED(status)) {
			wlr_log(WLR_ERROR, "%s exited unexpectedly (code %d)", programName,
				WEXITSTATUS(status));
		} else if (WIFSIGNALED(status)) {
			wlr_log(WLR_ERROR, "%s died unexpectedly (signal %d)", programName,
				WTERMSIG(status));
		}
		self.processId_ = -1;
	}
	return 0;
}

void OskProcess::handleClientDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	OskProcess* self = wl_container_of(listener, self, clientDestroy_);
	wl_list_remove(&self->clientDestroy_.link);
	wl_list_init(&self->clientDestroy_.link);
	self->client_ = nullptr;
}

} // namespace pane
