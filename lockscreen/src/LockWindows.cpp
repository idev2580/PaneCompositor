// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/LockWindows.hpp"

#include "pane/lockscreen/LockController.hpp"
#include "pane/lockscreen/SessionLockIntegration.hpp"

#include <QCoreApplication>
#include <QGuiApplication>

#include <cstdlib>
#include <QQmlEngine>
#include <QQuickView>
#include <QQuickItem>
#include <QScreen>
#include <QtWaylandClient/private/qwaylandintegration_p.h>
#include <QtWaylandClient/private/qwaylandscreen_p.h>
#include <QtWaylandClient/private/qwaylandwindow_p.h>

namespace pane::lockscreen {

LockWindows::LockWindows(SessionLockIntegration& integration,
	LockController& controller)
	: integration_{integration}, controller_{controller} {}

LockWindows::~LockWindows() = default;

bool LockWindows::start() {
	// Bind ext_session_lock_manager_v1 and lock before any window exists,
	// so the lock also holds with no screen at all (outputs switched off);
	// windows come with screenAdded. The compositor hides the global from
	// every client but the pane-lockscreen it started.
	auto* waylandIntegration = QtWaylandClient::QWaylandIntegration::instance();
	if (!waylandIntegration || !waylandIntegration->display() ||
			!integration_.initialize(waylandIntegration->display())) {
		qCritical("The compositor offers no ext-session-lock-v1");
		return false;
	}
	SessionLock* lock = integration_.lock();
	if (!lock) {
		return false;
	}
	connect(lock, &SessionLock::finished, this, &LockWindows::lockFinished);
	connect(qGuiApp, &QGuiApplication::screenAdded, this,
		&LockWindows::addScreen);
	connect(qGuiApp, &QGuiApplication::screenRemoved, this,
		&LockWindows::removeScreen);
	for (QScreen* screen : QGuiApplication::screens()) {
		addScreen(screen);
	}
	if (windows_.empty() && !failed_) {
		qWarning("No screen yet; waiting for one");
	}
	return true;
}

void LockWindows::addScreen(QScreen* screen) {
	if (windows_.contains(screen)) {
		return;
	}
	// Qt's placeholder screen (no wl_output at all) cannot get a lock
	// surface; the real screens come with screenAdded.
	auto* waylandScreen =
		dynamic_cast<QtWaylandClient::QWaylandScreen*>(screen->handle());
	if (!waylandScreen || !waylandScreen->output()) {
		return;
	}
	auto view = std::make_unique<QQuickView>();
	view->setScreen(screen);
	connect(view->engine(), &QQmlEngine::exit, this, &LockWindows::failed);
	view->resize(screen->size());
	view->setColor(QColor{0x17, 0x12, 0x2b});
	view->setResizeMode(QQuickView::SizeRootObjectToView);
	view->setInitialProperties(
		{{QStringLiteral("controller"), QVariant::fromValue(&controller_)}});
	view->loadFromModule("PaneLockscreen", "LockScreen");
	if (view->status() == QQuickView::Error) {
		for (const auto& error : view->errors()) {
			qCritical("%s", qPrintable(error.toString()));
		}
		failed();
		return;
	}
	view->create();
	auto* waylandWindow =
		dynamic_cast<QtWaylandClient::QWaylandWindow*>(view->handle());
	if (!waylandWindow) {
		qCritical("The lock window is not a Wayland window");
		failed();
		return;
	}
	waylandWindow->setShellIntegration(&integration_);
	// The compositor already covers the output and blocks input.
	if (!QMetaObject::invokeMethod(view->rootObject(), "prepare")) {
		failed();
		return;
	}
	windows_.emplace(screen, std::move(view));
}

void LockWindows::failed() {
	failed_ = true;
	// A screen without its lock window would stay black for good. Exit
	// instead: the compositor keeps the session locked when the lock
	// client goes away, and starts pane-lockscreen again. Queued, because this
	// can run before the event loop.
	QMetaObject::invokeMethod(qApp, [] { QCoreApplication::exit(EXIT_FAILURE); },
		Qt::QueuedConnection);
}

void LockWindows::removeScreen(QScreen* screen) {
	windows_.erase(screen);
}

} // namespace pane::lockscreen
