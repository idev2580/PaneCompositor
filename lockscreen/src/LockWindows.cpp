#include "pane/lockscreen/LockWindows.hpp"

#include "pane/lockscreen/LockController.hpp"
#include "pane/lockscreen/SessionLockIntegration.hpp"

#include <QGuiApplication>
#include <QQuickView>
#include <QScreen>
#include <QtWaylandClient/private/qwaylandwindow_p.h>

namespace pane::lockscreen {

LockWindows::LockWindows(SessionLockIntegration& integration,
	LockController& controller)
	: integration_{integration}, controller_{controller} {}

LockWindows::~LockWindows() = default;

bool LockWindows::start() {
	const QList<QScreen*> screens = QGuiApplication::screens();
	if (screens.isEmpty()) {
		qCritical("No screen to show the lock on");
		return false;
	}
	for (QScreen* screen : screens) {
		addScreen(screen);
	}
	if (!initialized_ || !integration_.currentLock()) {
		return false;
	}
	connect(integration_.currentLock(), &SessionLock::finished, this,
		&LockWindows::lockFinished);
	connect(qGuiApp, &QGuiApplication::screenAdded, this,
		&LockWindows::addScreen);
	connect(qGuiApp, &QGuiApplication::screenRemoved, this,
		&LockWindows::removeScreen);
	return true;
}

void LockWindows::addScreen(QScreen* screen) {
	if (windows_.contains(screen)) {
		return;
	}
	auto view = std::make_unique<QQuickView>();
	view->setScreen(screen);
	view->setColor(QColor{0x18, 0x1a, 0x20});
	view->setResizeMode(QQuickView::SizeRootObjectToView);
	view->setInitialProperties(
		{{QStringLiteral("controller"), QVariant::fromValue(&controller_)}});
	view->loadFromModule("PaneLockscreen", "LockScreen");
	if (view->status() == QQuickView::Error) {
		for (const auto& error : view->errors()) {
			qCritical("%s", qPrintable(error.toString()));
		}
		return;
	}
	view->create();
	auto* waylandWindow =
		dynamic_cast<QtWaylandClient::QWaylandWindow*>(view->handle());
	if (!waylandWindow) {
		qCritical("The lock window is not a Wayland window");
		return;
	}
	if (!initialized_) {
		// Binds ext_session_lock_manager_v1; the compositor hides it from
		// every client but the pane-lockscreen it started.
		if (!integration_.initialize(waylandWindow->display())) {
			qCritical("The compositor offers no ext-session-lock-v1");
			return;
		}
		initialized_ = true;
		integration_.lock();
	}
	waylandWindow->setShellIntegration(&integration_);
	view->show();
	windows_.emplace(screen, std::move(view));
}

void LockWindows::removeScreen(QScreen* screen) {
	windows_.erase(screen);
}

} // namespace pane::lockscreen
