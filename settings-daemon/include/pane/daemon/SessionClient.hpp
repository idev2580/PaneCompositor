// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::daemon {

// Client for org.pane.Compositor.Session (the compositor's session lock).
class SessionClient : public QObject {
	Q_OBJECT

public:
	explicit SessionClient(QObject* parent = nullptr);

	bool setIdlePolicy(bool enabled, uint delaySeconds, bool paused);

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
