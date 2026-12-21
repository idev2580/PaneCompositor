// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusContext>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// QList<QVariantMap> is D-Bus aa{sv}. Qt streams it via its container
// templates; it only needs qDBusRegisterMetaType() in main() before use
// (its QMetaType is pre-declared, so no Q_DECLARE_METATYPE here).

namespace pane::daemon {

class CompositorClient;
class SensorMonitor;
class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Display at
// /org/pane/Settings/Display. Every change is stored first and then
// forwarded to the compositor; auto_rotate is consumed locally and never
// sent to the compositor.
class DisplayService : public QObject, protected QDBusContext {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Display")

public:
	DisplayService(CompositorClient* client, SettingsStore* store,
		SensorMonitor* sensor, QObject* parent = nullptr);

public slots:
	QStringList GetOutputs();
	QVariantMap GetOutput(const QString& name);
	QList<QVariantMap> GetModes(const QString& name);
	bool ApplyOutput(const QString& name, const QVariantMap& config);
	bool SetPrimary(const QString& name);
	QString GetPrimary();
	QList<QVariantMap> GetTouchDevices();
	QStringList GetOutputTouch(const QString& name);
	bool SetOutputTouch(const QString& name, const QStringList& touches);
	// Whether X11 apps are enlarged on scaled monitors (default false).
	bool GetXwaylandScaleApps();
	bool SetXwaylandScaleApps(bool enabled);
	// Whether newly connected HiDPI monitors automatically adopt their
	// EDID-recommended scale (default true).
	bool GetAutoHiDpi();
	bool SetAutoHiDpi(bool enabled);

signals:
	void OutputsChanged();
	void OutputChanged(const QString& name);
	void TouchDevicesChanged();
	void XwaylandScaleAppsChanged();
	void AutoHiDpiChanged();

private:
	bool knownOutput(const QString& name);

	CompositorClient* client_;
	SettingsStore* store_;
	SensorMonitor* sensor_;
};

} // namespace pane::daemon
