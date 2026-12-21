// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
class CompositorShellClient;
class InputService;
class LockService;
class NetworkService;
class PortalSettingsService;
class PowerClient;
class PowerService;
class SensorMonitor;
class SessionClient;
class SettingsStore;
class ShellService;
class ShortcutClient;
class ShortcutService;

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
	void applyStoredXwayland();
	void applyStoredColors();
	void applyOrientation(unsigned transform);

private:
	SettingsStore* store_;
	CompositorClient* client_;
	InputClient* inputClient_;
	CompositorShellClient* compositorShell_;
	SensorMonitor* sensor_;
	DisplayService* service_;
	InputService* inputService_;
	ShellService* shellService_;
	PortalSettingsService* portalSettingsService_;
	PowerClient* powerClient_;
	PowerService* powerService_;
	SessionClient* sessionClient_;
	LockService* lockService_;
	NetworkService* networkService_;
	BluetoothService* bluetoothService_;
	BrightnessService* brightnessService_;
	BatteryService* batteryService_{};
	AudioService* audioService_;
	ShortcutClient* shortcutClient_;
	ShortcutService* shortcutService_;
};

} // namespace pane::daemon
