// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <systemd/sd-bus.h>
#include <wayland-server-core.h>

#include <cerrno>
#include <climits>
#include <cstdint>
#include <ctime>
#include <functional>
#include <poll.h>
#include <utility>

namespace pane {

// sd_bus_get_timeout(3) gives an absolute CLOCK_MONOTONIC deadline.
// Wayland disarms on zero. Round positive fractions up without overflowing.
constexpr int busTimerDelay(std::uint64_t deadline, std::uint64_t now) {
	if (deadline == UINT64_MAX) return 0;
	if (deadline <= now) return 1;
	const auto ms = 1 + (deadline - now - 1) / 1000;
	return ms > INT_MAX ? INT_MAX : static_cast<int>(ms);
}

// Owns both event sources. The adapter owns the private bus connection.
class DbusWatch final {
public:
	static constexpr int batchSize = 32;
	using Failure = std::function<void(const char*, int)>;

	DbusWatch() = default;
	~DbusWatch() { stop(); }
	DbusWatch(const DbusWatch&) = delete;
	DbusWatch& operator=(const DbusWatch&) = delete;

	bool start(wl_event_loop* loop, sd_bus* bus, Failure failure) {
		bus_ = bus;
		failure_ = std::move(failure);
		const int fd = sd_bus_get_fd(bus_);
		if (fd < 0) return fail("sd_bus_get_fd", -fd);
		io_ = wl_event_loop_add_fd(loop, fd, WL_EVENT_READABLE, onIo, this);
		if (!io_) return fail("wl_event_loop_add_fd", errno);
		timer_ = wl_event_loop_add_timer(loop, onTimer, this);
		if (!timer_) return fail("wl_event_loop_add_timer", errno);
		return dispatch();
	}

	bool active() const { return io_ != nullptr; }

	void stop() {
		if (io_) wl_event_source_remove(std::exchange(io_, nullptr));
		if (timer_) wl_event_source_remove(std::exchange(timer_, nullptr));
		continuation_ = false;
	}

	// Signals and asynchronous replies may queue writes outside dispatch.
	bool rearm() {
		if (!active()) return false;
		if (processing_) return true;
		const int events = sd_bus_get_events(bus_);
		if (events < 0) return fail("sd_bus_get_events", -events);
		if (events & (POLLHUP | POLLERR | POLLNVAL))
			return fail("poll error or hangup", EIO);
		std::uint32_t mask = 0;
		if (events & POLLIN) mask |= WL_EVENT_READABLE;
		if (events & POLLOUT) mask |= WL_EVENT_WRITABLE;
		if (wl_event_source_fd_update(io_, mask) < 0)
			return fail("wl_event_source_fd_update", errno);

		std::uint64_t deadline{};
		const int result = sd_bus_get_timeout(bus_, &deadline);
		if (result < 0) return fail("sd_bus_get_timeout", -result);
		// Further signals must not postpone an already scheduled batch.
		if (continuation_) return true;
		timespec now{};
		if (deadline != UINT64_MAX && clock_gettime(CLOCK_MONOTONIC, &now) < 0)
			return fail("clock_gettime", errno);
		const auto usec = static_cast<std::uint64_t>(now.tv_sec) * 1'000'000 +
			static_cast<std::uint64_t>(now.tv_nsec) / 1000;
		return arm(busTimerDelay(deadline, usec));
	}

private:
	bool fail(const char* operation, int error) {
		stop();
		sd_bus_close(bus_);
		failure_(operation, error);
		return false;
	}

	bool arm(int delay) {
		if (wl_event_source_timer_update(timer_, delay) < 0)
			return fail("wl_event_source_timer_update", errno);
		return true;
	}

	bool dispatch() {
		if (!active()) return false;
		processing_ = true;
		int result = 0;
		for (int i = 0; i < batchSize; ++i) {
			result = sd_bus_process(bus_, nullptr);
			if (result <= 0) break;
		}
		processing_ = false;
		if (result < 0) return fail("sd_bus_process", -result);
		// sd-bus can have more queued work even when the fd is quiet.
		const bool scheduled = continuation_;
		continuation_ = result > 0;
		if (!rearm()) return false;
		return !continuation_ || scheduled || arm(1);
	}

	static int onIo(int, std::uint32_t mask, void* data) {
		auto& watch = *static_cast<DbusWatch*>(data);
		if (mask & (WL_EVENT_HANGUP | WL_EVENT_ERROR))
			watch.fail("Wayland fd error or hangup", EIO);
		else
			watch.dispatch();
		return 0;
	}

	static int onTimer(void* data) {
		auto& watch = *static_cast<DbusWatch*>(data);
		watch.continuation_ = false;
		watch.dispatch();
		return 0;
	}

	sd_bus* bus_{};
	wl_event_source* io_{};
	wl_event_source* timer_{};
	Failure failure_;
	bool processing_{};
	bool continuation_{};
};

} // namespace pane
