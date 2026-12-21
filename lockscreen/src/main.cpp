// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// pane-lockscreen: the PaneCompositor lock screen
// (docs/design/LockScreen.md). Started by the compositor with its Wayland
// connection in WAYLAND_SOCKET; locks with ext-session-lock-v1, shows a
// lock window on every screen and exits after a correct PIN or password.
#include "pane/lockscreen/LockController.hpp"
#include "pane/lockscreen/LockWindows.hpp"
#include "pane/lockscreen/SessionLockIntegration.hpp"

#include <QGuiApplication>
#include <QQuickStyle>
#include <QtWaylandClient/private/qwaylanddisplay_p.h>
#include <QtWaylandClient/private/qwaylandintegration_p.h>

#include <cstdlib>

int main(int argc, char** argv) {
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	// Only the Wayland platform can lock; never fall back to another.
	qputenv("QT_QPA_PLATFORM", "wayland");
	QGuiApplication application{argc, argv};
	QGuiApplication::setApplicationName(QStringLiteral("pane-lockscreen"));
	QGuiApplication::setQuitOnLastWindowClosed(false);
	QQuickStyle::setStyle(QStringLiteral("Basic"));

	pane::lockscreen::SessionLockIntegration integration;
	pane::lockscreen::LockController controller;
	pane::lockscreen::LockWindows windows{integration, controller};
	if (!windows.start()) {
		return EXIT_FAILURE;
	}
	QObject::connect(&windows, &pane::lockscreen::LockWindows::lockFinished,
		&application, [] {
			qWarning("The compositor ended the lock");
			QCoreApplication::exit(EXIT_FAILURE);
		});
	// Unlocks and exits. The round trip makes sure the compositor read
	// unlock_and_destroy before the connection closes (the protocol asks
	// for a wl_display.sync; a hang-up is handled before buffered requests).
	const auto unlockAndExit = [](pane::lockscreen::SessionLock* lock) {
		lock->unlock();
		QtWaylandClient::QWaylandIntegration::instance()->display()
			->forceRoundTrip();
		QCoreApplication::exit(EXIT_SUCCESS);
	};
	QObject::connect(&controller,
		&pane::lockscreen::LockController::unlockRequested, &application,
		[&integration, unlockAndExit] {
			pane::lockscreen::SessionLock* lock = integration.currentLock();
			if (!lock) {
				return;
			}
			if (!lock->isLocked()) {
				// "locked" has not arrived yet; unlock once it does.
				QObject::connect(lock, &pane::lockscreen::SessionLock::locked,
					lock, [lock, unlockAndExit] { unlockAndExit(lock); },
					Qt::SingleShotConnection);
				return;
			}
			unlockAndExit(lock);
		});
	return application.exec();
}
