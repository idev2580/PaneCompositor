// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/EventLoopMonitor.hpp"
#include "pane/Wlroots.hpp"

namespace pane {
namespace {
constexpr int intervalMs = 1000;

long cpuMs(const rusage& usage) {
	return (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 +
		(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
}
} // namespace

EventLoopMonitor::EventLoopMonitor(wl_event_loop* loop)
	: timer_{wl_event_loop_add_timer(loop, tick, this)} {
	if (timer_) sample();
	else wlr_log(WLR_ERROR, "Could not monitor Wayland event loop delays");
}

EventLoopMonitor::~EventLoopMonitor() {
	if (timer_) wl_event_source_remove(timer_);
}

int EventLoopMonitor::tick(void* data) {
	static_cast<EventLoopMonitor*>(data)->sample();
	return 0;
}

void EventLoopMonitor::sample() {
	using namespace std::chrono;
	const auto now = steady_clock::now();
	rusage current{};
	getrusage(RUSAGE_THREAD, &current);
	const auto elapsed = duration_cast<milliseconds>(now - last_).count();
	if (last_ != steady_clock::time_point{} && elapsed >= intervalMs + 250) {
		wlr_log(WLR_ERROR, "Wayland event loop timer delayed by %lld ms "
			"(main thread over %lld ms: CPU %ld ms, major faults %ld, "
			"block inputs %ld, block outputs %ld)",
			static_cast<long long>(elapsed - intervalMs), static_cast<long long>(elapsed),
			cpuMs(current) - cpuMs(usage_), current.ru_majflt - usage_.ru_majflt,
			current.ru_inblock - usage_.ru_inblock, current.ru_oublock - usage_.ru_oublock);
	}
	last_ = now;
	usage_ = current;
	if (wl_event_source_timer_update(timer_, intervalMs) < 0) {
		wlr_log(WLR_ERROR, "Failed to arm Wayland event loop timer");
	}
}

} // namespace pane
