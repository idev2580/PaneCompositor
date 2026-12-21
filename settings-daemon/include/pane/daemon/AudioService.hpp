// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

namespace pane::daemon {

class PulseAudioClient;

// Session-bus endpoint: org.pane.Settings.Audio at
// /org/pane/Settings/Audio. Output volume per device (sink) through
// libpulse (docs/design/ControlPanel.md D6/D11). The sound server keeps
// volumes itself, so nothing is stored in the daemon JSON.
class AudioService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Audio")

public:
	explicit AudioService(QObject* parent = nullptr);

	void start();
	void stepDefaultVolume(double delta);
	void toggleDefaultMute();

public slots:
	bool GetAvailable();
	// One map per output device. Keys: device (s, sink name),
	// label (s), default (b).
	QList<QVariantMap> GetDevices();
	QString GetDefaultDevice();
	// Makes device the system's default output, as choosing a device in
	// plasma-pa does; streams without their own choice follow it.
	bool SetDefaultDevice(const QString& device);
	// -1.0 for an unknown device.
	double GetVolume(const QString& device);
	bool SetVolume(const QString& device, double value);
	bool GetMuted(const QString& device);
	bool SetMuted(const QString& device, bool muted);
	// Input devices (microphones), same keys and rules as the outputs.
	QList<QVariantMap> GetInputDevices();
	QString GetDefaultInputDevice();
	bool SetDefaultInputDevice(const QString& device);
	double GetInputVolume(const QString& device);
	bool SetInputVolume(const QString& device, double value);
	bool GetInputMuted(const QString& device);
	bool SetInputMuted(const QString& device, bool muted);

signals:
	void AvailableChanged();
	void DevicesChanged();
	void VolumeChanged();

private:
	PulseAudioClient* client_;
};

} // namespace pane::daemon
