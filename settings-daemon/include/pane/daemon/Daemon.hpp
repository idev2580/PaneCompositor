#pragma once

#include <QObject>

namespace pane::daemon {

class AudioService;
class BatteryService;
class BluetoothService;
class BrightnessService;
class CompositorClient;
class DisplayService;
class InputClient;
class InputService;
class NetworkService;
class PowerClient;
class PowerService;
class SensorMonitor;
class SettingsStore;
class ShellService;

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
	void applyStoredInputs();
	void applyOrientation(unsigned transform);

private:
	SettingsStore* store_;
	CompositorClient* client_;
	InputClient* inputClient_;
	SensorMonitor* sensor_;
	DisplayService* service_;
	InputService* inputService_;
	ShellService* shellService_;
	PowerClient* powerClient_;
	PowerService* powerService_;
	NetworkService* networkService_;
	BluetoothService* bluetoothService_;
	BrightnessService* brightnessService_;
	BatteryService* batteryService_{};
	AudioService* audioService_;
};

} // namespace pane::daemon
