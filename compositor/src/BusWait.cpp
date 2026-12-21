// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/BusWait.hpp"

#include <systemd/sd-bus.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <csignal>
#include <cstring>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace pane {
namespace {

constexpr std::uint64_t callTimeoutUs = 1000000;
constexpr int pollIntervalMs = 50;

bool nameHasOwner(sd_bus* bus, const char* name) {
	sd_bus_error error = SD_BUS_ERROR_NULL;
	sd_bus_message* rawReply = nullptr;
	const int callResult = sd_bus_call_method(bus, "org.freedesktop.DBus",
		"/org/freedesktop/DBus", "org.freedesktop.DBus", "NameHasOwner",
		&error, &rawReply, "s", name);
	sd_bus_error_free(&error);
	if (callResult < 0 || !rawReply) {
		if (rawReply) {
			sd_bus_message_unref(rawReply);
		}
		return false;
	}
	int owned = 0;
	const bool ok =
		sd_bus_message_read_basic(rawReply, 'b', &owned) >= 0 && owned != 0;
	sd_bus_message_unref(rawReply);
	return ok;
}

pid_t ownerPidOn(sd_bus* bus, const char* name) {
	sd_bus_creds* creds = nullptr;
	if (sd_bus_get_name_creds(bus, name, SD_BUS_CREDS_PID, &creds) < 0 ||
		!creds) {
		if (creds) {
			sd_bus_creds_unref(creds);
		}
		return -1;
	}
	pid_t pid = -1;
	if (sd_bus_creds_get_pid(creds, &pid) < 0) {
		pid = -1;
	}
	sd_bus_creds_unref(creds);
	return pid;
}

bool processGone(pid_t pid) {
	int status = 0;
	// Reaps our own children; ECHILD (not our child) falls through to
	// the existence probe below.
	if (::waitpid(pid, &status, WNOHANG) == pid) {
		return true;
	}
	return ::kill(pid, 0) != 0;
}

} // namespace

bool waitForBusName(const char* name, int timeoutMs) {
	if (!name || timeoutMs <= 0) {
		return false;
	}
	sd_bus* bus = nullptr;
	if (sd_bus_open_user(&bus) < 0 || !bus) {
		return false;
	}
	sd_bus_set_method_call_timeout(bus, callTimeoutUs);
	const auto deadline =
		std::chrono::steady_clock::now() + std::chrono::milliseconds{timeoutMs};
	bool owned = false;
	while (std::chrono::steady_clock::now() < deadline) {
		if (nameHasOwner(bus, name)) {
			owned = true;
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds{pollIntervalMs});
	}
	sd_bus_unref(bus);
	return owned;
}

pid_t busNameOwnerPid(const char* name) {
	if (!name) {
		return -1;
	}
	sd_bus* bus = nullptr;
	if (sd_bus_open_user(&bus) < 0 || !bus) {
		return -1;
	}
	sd_bus_set_method_call_timeout(bus, callTimeoutUs);
	const pid_t pid = ownerPidOn(bus, name);
	sd_bus_unref(bus);
	return pid;
}

bool executableMatches(pid_t pid, const char* expectedName) {
	if (pid <= 0 || !expectedName) {
		return false;
	}
	char linkPath[64]{};
	std::snprintf(linkPath, sizeof(linkPath), "/proc/%d/exe",
		static_cast<int>(pid));
	char target[4096]{};
	const ssize_t length =
		::readlink(linkPath, target, sizeof(target) - 1);
	if (length <= 0) {
		return false;
	}
	target[length] = '\0';
	const char* base = std::strrchr(target, '/');
	base = base ? base + 1 : target;
	return std::strcmp(base, expectedName) == 0;
}

bool terminateProcess(pid_t pid, int timeoutMs) {
	if (pid <= 0 || pid == ::getpid() || timeoutMs <= 0) {
		return false;
	}
	::kill(pid, SIGTERM);
	const auto deadline =
		std::chrono::steady_clock::now() + std::chrono::milliseconds{timeoutMs};
	bool escalated = false;
	while (std::chrono::steady_clock::now() < deadline) {
		if (processGone(pid)) {
			return true;
		}
		const auto remaining = deadline - std::chrono::steady_clock::now();
		if (!escalated &&
			remaining < std::chrono::milliseconds{timeoutMs} / 2) {
			::kill(pid, SIGKILL);
			escalated = true;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds{pollIntervalMs});
	}
	return processGone(pid);
}

bool reclaimBusName(
	const char* name, const char* expectedExecutable, int timeoutMs) {
	if (!name || !expectedExecutable || timeoutMs <= 0) {
		return false;
	}
	sd_bus* bus = nullptr;
	if (sd_bus_open_user(&bus) < 0 || !bus) {
		return false;
	}
	sd_bus_set_method_call_timeout(bus, callTimeoutUs);
	const auto deadline =
		std::chrono::steady_clock::now() + std::chrono::milliseconds{timeoutMs};
	bool free = false;
	while (std::chrono::steady_clock::now() < deadline) {
		if (!nameHasOwner(bus, name)) {
			free = true;
			break;
		}
		const pid_t owner = ownerPidOn(bus, name);
		if (owner <= 0 || owner == ::getpid() ||
			!executableMatches(owner, expectedExecutable)) {
			break;
		}
		const auto remaining = deadline - std::chrono::steady_clock::now();
		const int remainingMs = static_cast<int>(
			std::chrono::duration_cast<std::chrono::milliseconds>(remaining)
				.count());
		if (remainingMs <= 0 ||
			!terminateProcess(owner, remainingMs)) {
			break;
		}
	}
	sd_bus_unref(bus);
	return free;
}

} // namespace pane
