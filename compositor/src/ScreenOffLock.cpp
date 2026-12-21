// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ScreenOffLock.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>
#include <climits>
#include <ctime>

namespace pane {

ScreenOffLock::ScreenOffLock(Server& server) noexcept : server_{server} {}

std::unique_ptr<ScreenOffLock> ScreenOffLock::create(Server& server) {
	auto lock = std::unique_ptr<ScreenOffLock>{new ScreenOffLock{server}};
	return lock->initialize() ? std::move(lock) : nullptr;
}

bool ScreenOffLock::initialize() {
	timer_ = wl_event_loop_add_timer(server_.eventLoop(),
		&ScreenOffLock::handleTimer, this);
	return timer_ != nullptr;
}

ScreenOffLock::~ScreenOffLock() {
	if (timer_) {
		wl_event_source_remove(timer_);
		timer_ = nullptr;
	}
}

namespace {

std::uint64_t nowMillis() noexcept {
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<std::uint64_t>(now.tv_sec) * 1000U +
		static_cast<std::uint64_t>(now.tv_nsec) / 1000000U;
}

} // namespace

void ScreenOffLock::configure(bool enabled, std::uint32_t delaySeconds) {
	enabled_ = enabled;
	delaySeconds_ = delaySeconds;
	// While the screen is already off, the new delay still counts from
	// the moment it went off.
	arm();
}

void ScreenOffLock::screenOffChanged(bool off) {
	if (off && !screenOff_) {
		offSinceMillis_ = nowMillis();
	}
	screenOff_ = off;
	arm();
}

void ScreenOffLock::arm() {
	wl_event_source_timer_update(timer_, 0);
	if (!screenOff_ || !enabled_ || server_.sessionLocked()) {
		return;
	}
	const std::uint64_t delay = std::uint64_t{delaySeconds_} * 1000U;
	const std::uint64_t elapsed = nowMillis() - offSinceMillis_;
	if (elapsed >= delay) {
		server_.lockSession();
		return;
	}
	const std::uint64_t millis =
		std::min<std::uint64_t>(delay - elapsed, INT_MAX);
	// wl_event_source_timer_update(0) disarms, so wait at least 1 ms.
	wl_event_source_timer_update(timer_,
		std::max(1, static_cast<int>(millis)));
}

int ScreenOffLock::handleTimer(void* data) {
	auto& self = *static_cast<ScreenOffLock*>(data);
	if (self.screenOff_ && self.enabled_) {
		wlr_log(WLR_INFO, "Screen was off for %u s; locking",
			self.delaySeconds_);
		self.server_.lockSession();
	}
	return 0;
}

} // namespace pane
