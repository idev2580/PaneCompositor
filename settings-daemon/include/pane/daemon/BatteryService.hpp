// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QVariantMap>

namespace pane::daemon {

// Session-bus endpoint: org.pane.Settings.Battery at
// /org/pane/Settings/Battery. The battery state shown in the top bar, read
// from UPower's DisplayDevice (the combined state of all batteries, the
// device Plasma's battery applet shows through Solid/powerdevil) on the
// system bus. docs/design/ControlPanel.md D43.
class BatteryService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Battery")

public:
	explicit BatteryService(QObject* parent = nullptr);

public slots:
	// Keys: present (b, a battery exists), percentage (d, 0-100).
	QVariantMap GetState();

signals:
	void StateChanged();

private slots:
	void onPropertiesChanged(const QString& interfaceName,
		const QVariantMap& changed, const QStringList& invalidated);
	void onUPowerOwnerChanged();

private:
	void read();

	bool present_ = false;
	double percentage_ = 0.0;
};

} // namespace pane::daemon
