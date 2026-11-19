#pragma once

#include <QObject>

namespace pane::daemon {

class CompositorClient;
class DisplayService;
class SensorMonitor;
class SettingsStore;

// Owns the daemon's objects: loads stored settings, exports the D-Bus
// policy endpoint, applies stored configs to the compositor (at startup
// and on hotplug), and drives auto-rotate from the sensor.
class Daemon : public QObject {
	Q_OBJECT

public:
	explicit Daemon(QObject* parent = nullptr);

	bool start();

private slots:
	void applyStoredConfigs();
	void applyStoredTouch();
	void applyOrientation(unsigned transform);

private:
	SettingsStore* store_;
	CompositorClient* client_;
	SensorMonitor* sensor_;
	DisplayService* service_;
};

} // namespace pane::daemon
