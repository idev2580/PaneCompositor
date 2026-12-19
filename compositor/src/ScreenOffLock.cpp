#include "pane/ScreenOffLock.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>
#include <climits>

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

void ScreenOffLock::configure(bool enabled, std::uint32_t delaySeconds) {
	enabled_ = enabled;
	delaySeconds_ = delaySeconds;
	// A new setting applies from the next time the screen turns off.
	wl_event_source_timer_update(timer_, 0);
}

void ScreenOffLock::screenOffChanged(bool off) {
	screenOff_ = off;
	wl_event_source_timer_update(timer_, 0);
	if (!off || !enabled_ || server_.sessionLocked()) {
		return;
	}
	if (delaySeconds_ == 0) {
		server_.lockSession();
		return;
	}
	const std::uint64_t millis =
		std::min<std::uint64_t>(std::uint64_t{delaySeconds_} * 1000U, INT_MAX);
	wl_event_source_timer_update(timer_, static_cast<int>(millis));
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
