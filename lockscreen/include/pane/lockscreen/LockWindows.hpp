// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

#include <map>
#include <memory>

class QQuickView;
class QScreen;

namespace pane::lockscreen {

class LockController;
class SessionLockIntegration;

// One full-screen lock window per screen (answer 8: every screen shows
// the clock, the user, the field and the number pad). Screens that appear
// while locked get a window too.
class LockWindows final : public QObject {
	Q_OBJECT
public:
	LockWindows(SessionLockIntegration& integration, LockController& controller);
	~LockWindows() override;

	// Locks the session and shows the windows. False when the compositor
	// offers no session lock to this program.
	bool start();

Q_SIGNALS:
	// The lock ended without an unlock by us (refused or cancelled).
	void lockFinished();

private:
	void addScreen(QScreen* screen);
	void removeScreen(QScreen* screen);
	void failed();
	bool failed_{false};

	SessionLockIntegration& integration_;
	LockController& controller_;
	std::map<QScreen*, std::unique_ptr<QQuickView>> windows_;
};

} // namespace pane::lockscreen
