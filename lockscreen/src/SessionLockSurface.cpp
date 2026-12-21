// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/SessionLockSurface.hpp"

#include "pane/lockscreen/SessionLockIntegration.hpp"

#include <QtWaylandClient/private/qwaylandscreen_p.h>
#include <QtWaylandClient/private/qwaylandsurface_p.h>
#include <QtWaylandClient/private/qwaylandwindow_p.h>

namespace pane::lockscreen {

SessionLockSurface::SessionLockSurface(SessionLock& lock,
	QtWaylandClient::QWaylandWindow* window)
	: QtWaylandClient::QWaylandShellSurface(window) {
	QtWaylandClient::QWaylandScreen* screen = window->waylandScreen();
	if (!screen || !screen->output()) {
		qWarning("Lock window has no Wayland output");
		return;
	}
	init(lock.get_lock_surface(window->waylandSurface()->object(),
		screen->output()));
}

SessionLockSurface::~SessionLockSurface() {
	if (isInitialized()) {
		destroy();
	}
}

void SessionLockSurface::ext_session_lock_surface_v1_configure(
	uint32_t serial, uint32_t width, uint32_t height) {
	// ack_configure is sent in applyConfigure, right before the window
	// takes the new size: a frame committed at the old size after the ack
	// would be a dimensions_mismatch protocol error (output rotation).
	pendingSerial_ = serial;
	hasPendingSerial_ = true;
	pendingSize_ = QSize{static_cast<int>(width), static_cast<int>(height)};
	if (!configured_) {
		configured_ = true;
		applyConfigure();
		sendExpose();
	} else {
		// Later configures are resizes: apply them between frames.
		window()->applyConfigureWhenPossible();
	}
}

void SessionLockSurface::applyConfigure() {
	if (hasPendingSerial_) {
		ack_configure(pendingSerial_);
		hasPendingSerial_ = false;
	}
	window()->resizeFromApplyConfigure(pendingSize_);
}

void SessionLockSurface::sendExpose() {
	window()->updateExposure();
}

} // namespace pane::lockscreen
