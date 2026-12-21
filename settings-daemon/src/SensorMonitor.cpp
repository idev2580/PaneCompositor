// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SensorMonitor.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QVariantMap>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "net.hadess.SensorProxy";
constexpr const char* objectPath = "/net/hadess/SensorProxy";
constexpr const char* propertiesInterface = "org.freedesktop.DBus.Properties";

} // namespace

std::optional<unsigned> SensorMonitor::orientationToTransform(
	const QString& orientation) {
	if (orientation == QStringLiteral("normal")) {
		return 0;
	}
	if (orientation == QStringLiteral("left-up")) {
		return 1;
	}
	if (orientation == QStringLiteral("bottom-up")) {
		return 2;
	}
	if (orientation == QStringLiteral("right-up")) {
		return 3;
	}
	return std::nullopt;
}

SensorMonitor::SensorMonitor(QObject* parent) : QObject{parent} {
	// iio-sensor-proxy forgets claims when it restarts, and may also start
	// after the daemon: claim again whenever it (re)appears.
	auto* watcher = new QDBusServiceWatcher{QString::fromLatin1(serviceName),
		QDBusConnection::systemBus(), QDBusServiceWatcher::WatchForRegistration, this};
	connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
		qInfo() << "Sensor proxy appeared, claiming the accelerometer";
		start();
	});
}

bool SensorMonitor::start() {
	QDBusConnectionInterface* bus = QDBusConnection::systemBus().interface();
	if (!bus || !bus->isServiceRegistered(QString::fromLatin1(serviceName))) {
		qInfo() << "Sensor proxy not available, auto-rotate disabled";
		return false;
	}
	delete proxy_;
	proxy_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(serviceName),
		QDBusConnection::systemBus(), this};
	const QVariant hasAccelerometer = proxy_->property("HasAccelerometer");
	if (hasAccelerometer.isValid() && !hasAccelerometer.toBool()) {
		qInfo() << "No accelerometer reported, auto-rotate disabled";
		return false;
	}
	const QDBusReply<void> claimed =
		proxy_->call(QStringLiteral("ClaimAccelerometer"));
	if (!claimed.isValid()) {
		qWarning() << "ClaimAccelerometer failed:"
				   << claimed.error().message();
	}
	if (!watchingProperties_) {
		if (!QDBusConnection::systemBus().connect(QString::fromLatin1(serviceName),
				QString::fromLatin1(objectPath), QString::fromLatin1(propertiesInterface),
				QStringLiteral("PropertiesChanged"), this,
				SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)))) {
			qWarning() << "Failed to watch sensor properties";
			return false;
		}
		watchingProperties_ = true;
	}
	const QVariant orientation = proxy_->property("AccelerometerOrientation");
	if (orientation.isValid()) {
		updateOrientation(orientation.toString());
	}
	return true;
}

void SensorMonitor::onPropertiesChanged(const QString& interface,
	const QVariantMap& changed, const QStringList& invalidated) {
	static_cast<void>(invalidated);
	if (interface != QString::fromLatin1(serviceName)) {
		return;
	}
	if (changed.contains(QStringLiteral("AccelerometerOrientation"))) {
		updateOrientation(
			changed.value(QStringLiteral("AccelerometerOrientation")).toString());
	}
}

void SensorMonitor::updateOrientation(const QString& orientation) {
	const std::optional<unsigned> transform =
		orientationToTransform(orientation);
	if (!transform || transform == current_) {
		return;
	}
	current_ = transform;
	emit orientationChanged(*current_);
}

} // namespace pane::daemon
