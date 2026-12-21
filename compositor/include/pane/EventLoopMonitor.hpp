// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <chrono>
#include <sys/resource.h>

struct wl_event_loop;
struct wl_event_source;

namespace pane {

class EventLoopMonitor final {
public:
	explicit EventLoopMonitor(wl_event_loop* loop);
	~EventLoopMonitor();
	EventLoopMonitor(const EventLoopMonitor&) = delete;
	EventLoopMonitor& operator=(const EventLoopMonitor&) = delete;

private:
	static int tick(void* data);
	void sample();

	wl_event_source* timer_{};
	std::chrono::steady_clock::time_point last_{};
	rusage usage_{};
};

} // namespace pane
