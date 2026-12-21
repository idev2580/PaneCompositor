// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/BusWait.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
// org.freedesktop.DBus is owned on every live bus, so it doubles as a
// bus-availability probe: bus-dependent assertions adapt to it instead
// of assuming an environment.
bool busUp() {
	return pane::busNameOwnerPid("org.freedesktop.DBus") > 0;
}
pid_t spawnSleeper() {
	const pid_t child = ::fork();
	if (child == 0) {
		::sleep(30);
		::_Exit(EXIT_SUCCESS);
	}
	return child;
}
}

int main() {
	// Invalid arguments never touch the bus.
	require(!pane::waitForBusName(nullptr, 1000),
		"A null name must fail");
	require(!pane::waitForBusName("org.pane.Settings", 0),
		"A non-positive timeout must fail");
	require(pane::busNameOwnerPid(nullptr) < 0,
		"A null name has no owner PID");
	require(!pane::executableMatches(-1, "pane-settings-daemon"),
		"An invalid PID matches nothing");
	require(!pane::terminateProcess(-1, 1000),
		"An invalid PID terminates nothing");

	// Nobody owns this name: false after roughly the timeout with a bus,
	// fast without one, but never a hang either way.
	const auto start = std::chrono::steady_clock::now();
	require(!pane::waitForBusName("org.pane.Test.UnownedName", 200),
		"An unowned name must fail");
	const auto elapsed = std::chrono::steady_clock::now() - start;
	require(elapsed < std::chrono::seconds{10},
		"An unowned name must fail without hanging");

	if (busUp()) {
		require(pane::waitForBusName("org.freedesktop.DBus", 2000),
			"An owned name must succeed");
		require(pane::reclaimBusName("org.pane.Test.UnownedName",
				"pane-settings-daemon", 2000),
			"An unowned name needs no reclaim");
	} else {
		require(!pane::reclaimBusName("org.pane.Test.UnownedName",
				"pane-settings-daemon", 2000),
			"Nothing can be reclaimed without a bus");
	}

	// Own executable: matches its file name, nothing else.
	require(pane::executableMatches(::getpid(), "pane-bus-wait-test"),
		"The test binary must match its own name");
	require(!pane::executableMatches(::getpid(), "pane-settings-daemon"),
		"The test binary must not match another name");

	// Real child process: terminated and reaped, quickly.
	const pid_t sleeper = spawnSleeper();
	require(sleeper > 0, "The sleeper child must spawn");
	const auto killStart = std::chrono::steady_clock::now();
	require(pane::terminateProcess(sleeper, 5000),
		"The sleeper must be terminated");
	const auto killElapsed = std::chrono::steady_clock::now() - killStart;
	require(killElapsed < std::chrono::seconds{5},
		"Termination must not eat the whole timeout");
	int status = 0;
	require(::waitpid(sleeper, &status, WNOHANG) != 0,
		"The sleeper must already be reaped");
	require(pane::terminateProcess(sleeper, 1000),
		"Terminating a gone process succeeds");
	return EXIT_SUCCESS;
}
