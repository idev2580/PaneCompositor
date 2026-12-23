// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// Standalone C++20 test. Link wayland-server only, using the sd-bus stubs below.
#include "pane/DbusWatch.hpp"

#include <cstdlib>
#include <iostream>
#include <unistd.h>

using pane::busTimerDelay;
using pane::DbusWatch;

static_assert(busTimerDelay(UINT64_MAX, 10) == 0);
static_assert(busTimerDelay(0, 10) == 1);
static_assert(busTimerDelay(10, 10) == 1);
static_assert(busTimerDelay(5'000'001, 5'000'000) == 1);
static_assert(busTimerDelay(5'001'000, 5'000'000) == 1);
static_assert(busTimerDelay(5'001'001, 5'000'000) == 2);
static_assert(busTimerDelay(UINT64_MAX - 1, 0) == INT_MAX);

struct sd_bus {
	int fd;
	int pending{};
	int calls{};
	int events{POLLIN};
	int timeoutResult{};
	int closes{};
};

extern "C" {
int sd_bus_get_fd(sd_bus* bus) { return bus->fd; }
int sd_bus_get_events(sd_bus* bus) { return bus->events; }
int sd_bus_get_timeout(sd_bus* bus, std::uint64_t* deadline) {
	*deadline = UINT64_MAX;
	return bus->timeoutResult;
}
int sd_bus_process(sd_bus* bus, sd_bus_message**) {
	++bus->calls;
	if (bus->pending <= 0) return bus->pending;
	--bus->pending;
	return 1;
}
void sd_bus_close(sd_bus* bus) { ++bus->closes; }
}

namespace {
void require(bool ok, const char* message) {
	if (!ok) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
}

int main() {
	auto* loop = wl_event_loop_create();
	require(loop, "Cannot create Wayland event loop");
	int fds[2];
	require(pipe(fds) == 0, "Cannot create test pipe");
	int errors = 0;
	auto failed = [&](const char*, int) { ++errors; };

	// Keep the pipe empty. Only the continuation timer can make progress.
	sd_bus bus{fds[0], DbusWatch::batchSize * 2 + 1};
	DbusWatch watch;
	require(watch.start(loop, &bus, failed), "Cannot start watch");
	require(bus.calls == DbusWatch::batchSize, "Unbounded first dispatch");
	require(watch.rearm(), "Signal rearm failed");
	require(wl_event_loop_dispatch(loop, 500) == 0 &&
		bus.pending == 1, "Missing or unbounded second batch");
	require(wl_event_loop_dispatch(loop, 500) == 0 &&
		bus.pending == 0 && errors == 0, "Lost final queued message");
	watch.stop();

	for (int i = 0; i < 4; ++i) {
		sd_bus broken{fds[0]};
		if (i == 0) broken.pending = -ECONNRESET;
		if (i == 1) broken.events = -ENOTCONN;
		if (i == 2) broken.timeoutResult = -EIO;
		if (i == 3) broken.events = POLLERR;
		DbusWatch other;
		require(!other.start(loop, &broken, failed), "Accepted broken bus");
		require(!other.active() && !other.rearm() && broken.closes == 1 &&
			errors == i + 1, "Failed watch still active or closed twice");
	}

	// A failed update must also remove a previously armed timer.
	sd_bus queued{fds[0], DbusWatch::batchSize + 1};
	DbusWatch interrupted;
	require(interrupted.start(loop, &queued, failed), "Cannot queue batch");
	queued.timeoutResult = -EIO;
	require(!interrupted.rearm() && !interrupted.active(),
		"Failed update left sources armed");
	require(wl_event_loop_dispatch(loop, 10) == 0 &&
		queued.calls == DbusWatch::batchSize && queued.closes == 1 &&
		errors == 5, "Timer survived a failed update");

	// Drop the writing end to deliver a real WL_EVENT_HANGUP.
	DbusWatch hup;
	require(hup.start(loop, &bus, failed), "Cannot watch pipe");
	const int before = bus.calls;
	close(fds[1]);
	require(wl_event_loop_dispatch(loop, 500) == 0 && !hup.active(),
		"Hangup did not stop the watch");
	require(wl_event_loop_dispatch(loop, 0) == 0 && bus.calls == before &&
		errors == 6 && bus.closes == 1, "Repeated dispatch after hangup");
	close(fds[0]);
	wl_event_loop_destroy(loop);
}
