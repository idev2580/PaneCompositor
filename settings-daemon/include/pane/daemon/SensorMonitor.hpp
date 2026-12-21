// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>

#include <optional>

class QDBusInterface;

namespace pane::daemon {

// Accelerometer orientation from iio-sensor-proxy
// (net.hadess.SensorProxy on the system bus). When the proxy is missing,
// start() fails and auto-rotate stays inert.
class SensorMonitor : public QObject {
	Q_OBJECT

public:
	// Maps "normal", "right-up", "bottom-up", "left-up" to the matching
	// wl_output_transform value. Anything else yields nullopt.
	[[nodiscard]] static std::optional<unsigned> orientationToTransform(
		const QString& orientation);

	explicit SensorMonitor(QObject* parent = nullptr);

	bool start();
	[[nodiscard]] std::optional<unsigned> currentTransform() const {
		return current_;
	}

signals:
	void orientationChanged(unsigned transform);

private slots:
	void onPropertiesChanged(const QString& interface,
		const QVariantMap& changed, const QStringList& invalidated);

private:
	void updateOrientation(const QString& orientation);

	QDBusInterface* proxy_{nullptr};
	bool watchingProperties_{false};
	std::optional<unsigned> current_;
};

} // namespace pane::daemon
