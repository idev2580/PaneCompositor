// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/SessionLockIntegration.hpp"

#include "pane/lockscreen/SessionLockSurface.hpp"

#include <QtWaylandClient/private/qwaylandwindow_p.h>

namespace pane::lockscreen {

// Version 1 is the only version of ext_session_lock_manager_v1.
SessionLockIntegration::SessionLockIntegration()
	: QWaylandShellIntegrationTemplate<SessionLockIntegration>(1) {}

SessionLockIntegration::~SessionLockIntegration() {
	if (lock_ && lock_->isLocked() && !lock_->isUnlocked()) {
		// The lock must stay (a dying lock screen keeps the session
		// locked), so its proxy is not destroyed. Leak the whole object
		// too: the proxy's listener still points at it.
		static_cast<void>(lock_.release());
	}
	lock_.reset();
	if (isInitialized()) {
		destroy();
	}
}

SessionLock* SessionLockIntegration::lock() {
	if (!lock_ && isInitialized()) {
		lock_ = std::make_unique<SessionLock>(
			QtWayland::ext_session_lock_manager_v1::lock());
	}
	return lock_.get();
}

QtWaylandClient::QWaylandShellSurface*
SessionLockIntegration::createShellSurface(
	QtWaylandClient::QWaylandWindow* window) {
	if (!lock_ || !lock_->isInitialized() || lock_->isFinished() ||
			lock_->isUnlocked()) {
		qWarning("No session lock: cannot give a lock surface to a window");
		return nullptr;
	}
	return new SessionLockSurface(*lock_, window);
}

SessionLock::SessionLock(::ext_session_lock_v1* object)
	: QtWayland::ext_session_lock_v1(object) {}

SessionLock::~SessionLock() {
	if (!isInitialized() || unlocked_) {
		return;
	}
	// The protocol forbids destroy after "locked": leaving the object
	// alone keeps the session locked, which is what a dying lock screen
	// must do.
	if (!locked_) {
		destroy();
	}
}

void SessionLock::unlock() {
	if (!locked_ || unlocked_ || !isInitialized()) {
		return;
	}
	unlocked_ = true;
	unlock_and_destroy();
}

void SessionLock::ext_session_lock_v1_locked() {
	locked_ = true;
	Q_EMIT locked();
}

void SessionLock::ext_session_lock_v1_finished() {
	finished_ = true;
	Q_EMIT finished();
}

} // namespace pane::lockscreen
