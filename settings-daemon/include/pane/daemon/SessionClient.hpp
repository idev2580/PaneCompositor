#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::daemon {

// Client for org.pane.Compositor.Session (the compositor's session lock).
class SessionClient : public QObject {
	Q_OBJECT

public:
	explicit SessionClient(QObject* parent = nullptr);

	bool setLockAfterScreenOff(bool enabled, uint delaySeconds);

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
