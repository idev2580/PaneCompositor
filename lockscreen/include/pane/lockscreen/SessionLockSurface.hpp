// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "qwayland-ext-session-lock-v1.h"

#include <QSize>
#include <QtWaylandClient/private/qwaylandshellsurface_p.h>

namespace pane::lockscreen {

class SessionLock;

// The ext_session_lock_surface_v1 role of one lock window. The compositor
// decides the size (the whole output); the window shows nothing until the
// first configure, and its first commit carries a buffer of exactly that
// size, as the protocol requires.
class SessionLockSurface final
	: public QtWaylandClient::QWaylandShellSurface,
	  public QtWayland::ext_session_lock_surface_v1 {
public:
	SessionLockSurface(SessionLock& lock, QtWaylandClient::QWaylandWindow* window);
	~SessionLockSurface() override;

	[[nodiscard]] bool isExposed() const override { return configured_; }
	// Committing the role without a buffer, or before the first
	// ack_configure, is a protocol error for lock surfaces.
	[[nodiscard]] bool commitSurfaceRole() const override { return false; }
	void applyConfigure() override;

protected:
	void ext_session_lock_surface_v1_configure(uint32_t serial,
		uint32_t width, uint32_t height) override;

private:
	void sendExpose();

	QSize pendingSize_;
	uint32_t pendingSerial_{0};
	bool hasPendingSerial_{false};
	bool configured_{false};
};

} // namespace pane::lockscreen
