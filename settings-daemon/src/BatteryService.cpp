// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BatteryService.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QStringList>

namespace pane::daemon {
namespace {

const QString upowerService = QStringLiteral("org.freedesktop.UPower");
const QString displayDevicePath = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
const QString deviceInterface = QStringLiteral("org.freedesktop.UPower.Device");

const QString propertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");

// Properties of DisplayDevice that change what is shown; others (energy,
// time estimates, update time) change often and are not read again.
const QStringList shownProperties{QStringLiteral("Type"), QStringLiteral("IsPresent"),
	QStringLiteral("Percentage")};

QVariantMap getAll(const QString& path, const QString& interfaceName) {
	QDBusMessage call = QDBusMessage::createMethodCall(
		upowerService, path, propertiesInterface, QStringLiteral("GetAll"));
	call << interfaceName;
	const QDBusMessage reply = QDBusConnection::systemBus().call(call, QDBus::Block, 2000);
	if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
		if (reply.type() == QDBusMessage::ErrorMessage) {
			qInfo() << "Battery: UPower unavailable:" << reply.errorMessage();
		}
		return {};
	}
	return qdbus_cast<QVariantMap>(reply.arguments().constFirst());
}

} // namespace

BatteryService::BatteryService(QObject* parent) : QObject{parent} {
	QDBusConnection bus = QDBusConnection::systemBus();
	bus.connect(upowerService, displayDevicePath, propertiesInterface,
		QStringLiteral("PropertiesChanged"), this,
		SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));

	// UPower may start after the daemon or restart.
	auto* watcher = new QDBusServiceWatcher{upowerService, bus,
		QDBusServiceWatcher::WatchForOwnerChange, this};
	connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
		&BatteryService::onUPowerOwnerChanged);
	read();
}

QVariantMap BatteryService::GetState() {
	return QVariantMap{
		{QStringLiteral("present"), present_},
		{QStringLiteral("percentage"), percentage_},
	};
}

void BatteryService::onPropertiesChanged(
	const QString& interfaceName, const QVariantMap& changed, const QStringList& invalidated) {
	if (interfaceName != deviceInterface) {
		return;
	}
	for (const QString& name : shownProperties) {
		if (changed.contains(name) || invalidated.contains(name)) {
			read();
			return;
		}
	}
}

void BatteryService::onUPowerOwnerChanged() {
	read();
}

void BatteryService::read() {
	const QVariantMap device = getAll(displayDevicePath, deviceInterface);
	// DisplayDevice Type is Battery (2) when there is any battery, and
	// IsPresent tells whether it is there now.
	const bool present = device.value(QStringLiteral("Type")).toUInt() == 2 &&
		device.value(QStringLiteral("IsPresent")).toBool();
	const double percentage = device.value(QStringLiteral("Percentage")).toDouble();
	if (present == present_ && qFuzzyCompare(percentage + 1.0, percentage_ + 1.0)) {
		return;
	}
	present_ = present;
	percentage_ = percentage;
	emit StateChanged();
}

} // namespace pane::daemon
