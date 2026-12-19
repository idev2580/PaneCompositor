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
	ack_configure(serial);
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
	window()->resizeFromApplyConfigure(pendingSize_);
}

void SessionLockSurface::sendExpose() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
	window()->updateExposure();
#else
	window()->handleExpose(QRect{QPoint{}, pendingSize_});
#endif
}

} // namespace pane::lockscreen
