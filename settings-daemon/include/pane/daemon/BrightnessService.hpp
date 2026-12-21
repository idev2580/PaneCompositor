// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/daemon/BacklightDevice.hpp"

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantMap>

#include <optional>

namespace pane::daemon {

class BacklightMonitor;
class CompositorClient;
class DdcClient;
class SettingsStore;

// Session-bus endpoint: org.pane.Settings.Brightness at
// /org/pane/Settings/Brightness. Per-monitor brightness, addressed by
// compositor output (connector) name. The built-in panel uses the kernel
// backlight (BacklightDevice); external monitors use DDC/CI through
// ddcutil-service (DdcClient). Values are 0.0-1.0 and stored per monitor
// ID in the daemon JSON, then re-applied whenever the monitor appears
// (docs/design/ControlPanel.md D3/D5/D10).
class BrightnessService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Brightness")

public:
	BrightnessService(CompositorClient* client, SettingsStore* store,
		QObject* parent = nullptr);

	// Detects devices and re-applies stored values. Called at startup
	// and on output hotplug.
	void refresh();
	// Steps brightness of the built-in panel (or the first controllable
	// display when none is internal) by `delta` in [-1.0, 1.0].
	void stepBrightness(double delta);

public slots:
	// One map per controllable monitor. Keys: output (s), label (s),
	// kind (s: "backlight" or "ddc"), internal (b).
	QList<QVariantMap> GetDevices();
	// -1.0 when the output is not controllable or not read yet.
	double GetBrightness(const QString& output);
	bool SetBrightness(const QString& output, double value);

signals:
	void DevicesChanged();
	void BrightnessChanged(const QString& output);

private:
	struct Entry {
		QString output;
		QString label;
		QString monitorId;
		bool internal{};
		QString edid; // empty for the backlight
	};

	void rebuild();
	void restoreStored();
	// A backlight change event (BacklightMonitor); emits BrightnessChanged
	// for the built-in output and stores the value when it differs from the
	// last one seen.
	void backlightChanged(const QString& name);
	[[nodiscard]] const Entry* entry(const QString& output) const;

	CompositorClient* client_;
	SettingsStore* store_;
	DdcClient* ddc_;
	std::optional<BacklightDevice> backlight_;
	BacklightMonitor* backlightMonitor_;
	// Last backlight value seen or written, so our own writes and repeated
	// events do not signal again (powerdevil onDeviceChanged does the same).
	std::optional<double> lastBacklight_;
	QList<Entry> entries_;
	QSet<QString> restored_;
};

} // namespace pane::daemon
