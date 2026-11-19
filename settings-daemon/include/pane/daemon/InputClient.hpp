#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Inputs on the session bus.
// All calls run on the caller's thread; the compositor answers from its
// own main loop, so calls return quickly under normal conditions.
class InputClient : public QObject {
	Q_OBJECT

public:
	explicit InputClient(QObject* parent = nullptr);

	void subscribe();

	bool tapToClick(bool* ok = nullptr);
	bool setTapToClick(bool enabled);

signals:
	void tapToClickChanged();

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
