#pragma once

#include <QObject>
#include <QString>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Power on the session bus:
// pushes the stored power button and lid actions to the compositor.
class PowerClient : public QObject {
	Q_OBJECT

public:
	explicit PowerClient(QObject* parent = nullptr);

	bool setPowerButtonAction(const QString& action);
	bool setLidCloseAction(const QString& action);

private:
	bool call(const char* method, const QString& action);

	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
