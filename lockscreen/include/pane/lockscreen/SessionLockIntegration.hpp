// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "qwayland-ext-session-lock-v1.h"

#include <QObject>
#include <QtWaylandClient/private/qwaylandshellintegration_p.h>

#include <memory>

namespace pane::lockscreen {

class SessionLock;

// Qt shell integration for ext-session-lock-v1 (wayland-protocols,
// staging): it gives each lock window the ext_session_lock_surface_v1 role
// instead of xdg_toplevel, the way LayerShellQt gives the layer-shell
// role. Set on a window with QWaylandWindow::setShellIntegration before
// the window is shown.
class SessionLockIntegration final
	: public QtWaylandClient::QWaylandShellIntegrationTemplate<
		  SessionLockIntegration>,
	  public QtWayland::ext_session_lock_manager_v1 {
public:
	SessionLockIntegration();
	~SessionLockIntegration() override;

	// Asks the compositor to lock. Call once, after initialize().
	SessionLock* lock();
	[[nodiscard]] SessionLock* currentLock() const noexcept {
		return lock_.get();
	}

	QtWaylandClient::QWaylandShellSurface* createShellSurface(
		QtWaylandClient::QWaylandWindow* window) override;

private:
	std::unique_ptr<SessionLock> lock_;
};

// The ext_session_lock_v1 object. locked(): the compositor shows only
// lock surfaces now. finished(): the compositor refused or ended the lock;
// the lock surfaces are useless and the program should exit.
class SessionLock final : public QObject, public QtWayland::ext_session_lock_v1 {
	Q_OBJECT
public:
	explicit SessionLock(::ext_session_lock_v1* object);
	~SessionLock() override;

	[[nodiscard]] bool isLocked() const noexcept { return locked_; }
	[[nodiscard]] bool isFinished() const noexcept { return finished_; }
	[[nodiscard]] bool isUnlocked() const noexcept { return unlocked_; }
	// Unlocks (unlock_and_destroy). Only valid after locked().
	void unlock();

Q_SIGNALS:
	void locked();
	void finished();

protected:
	void ext_session_lock_v1_locked() override;
	void ext_session_lock_v1_finished() override;

private:
	bool locked_{false};
	bool finished_{false};
	bool unlocked_{false};
};

} // namespace pane::lockscreen
