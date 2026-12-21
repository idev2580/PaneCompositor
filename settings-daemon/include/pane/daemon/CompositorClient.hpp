// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Display on the session bus.
// All calls run on the caller's thread; the compositor answers from its
// own main loop, so calls return quickly under normal conditions.
class CompositorClient : public QObject {
	Q_OBJECT

public:
	explicit CompositorClient(QObject* parent = nullptr);

	void subscribe();

	bool waitForCompositor(int timeoutMs);
	QStringList outputs();
	QVariantMap outputInfo(const QString& name, bool* ok = nullptr);
	QList<QVariantMap> modes(const QString& name, bool* ok = nullptr);
	bool applyOutput(const QString& name, const QVariantMap& config);
	bool setPrimary(const QString& name);
	QString primary();
	QList<QVariantMap> touchDevices(bool* ok = nullptr);
	QStringList outputTouch(const QString& name, bool* ok = nullptr);
	bool setOutputTouch(const QString& name, const QStringList& touches);
	bool xwaylandScaleApps(bool* ok = nullptr);
	bool setXwaylandScaleApps(bool enabled);

signals:
	void outputsChanged();
	void outputChanged(const QString& name);
	void touchDevicesChanged();
	void xwaylandScaleAppsChanged();

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
