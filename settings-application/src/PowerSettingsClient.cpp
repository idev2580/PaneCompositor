// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/PowerSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Power";
constexpr const char* interfaceName = "org.pane.Settings.Power";

} // namespace

PowerSettingsClient::PowerSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("PowerButtonActionChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("LidCloseActionChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ScreenOffTimeoutChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("AutoSuspendTimeoutChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ShowBatteryPercentageChanged"), this,
		SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&PowerSettingsClient::onServiceOwnerChanged);
	refresh();
}

void PowerSettingsClient::refresh() {
	setAvailable(queryDaemon());
}

bool PowerSettingsClient::setPowerButtonAction(const QString& action) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetPowerButtonAction"), action);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool PowerSettingsClient::setLidCloseAction(const QString& action) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetLidCloseAction"), action);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool PowerSettingsClient::setScreenOffTimeout(uint seconds) {
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetScreenOffTimeout"), QVariant::fromValue(seconds));
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool PowerSettingsClient::setAutoSuspendTimeout(uint seconds) {
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetAutoSuspendTimeout"), QVariant::fromValue(seconds));
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool PowerSettingsClient::setShowBatteryPercentage(bool show) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetShowBatteryPercentage"), show);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

void PowerSettingsClient::onDaemonChanged() {
	refresh();
}

void PowerSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool PowerSettingsClient::queryDaemon() {
	const QDBusReply<QString> button =
		iface_->call(QStringLiteral("GetPowerButtonAction"));
	const QDBusReply<QString> lid =
		iface_->call(QStringLiteral("GetLidCloseAction"));
	const QDBusReply<uint> timeout =
		iface_->call(QStringLiteral("GetScreenOffTimeout"));
	const QDBusReply<uint> autoSuspend =
		iface_->call(QStringLiteral("GetAutoSuspendTimeout"));
	const QDBusReply<bool> showBattery =
		iface_->call(QStringLiteral("GetShowBatteryPercentage"));
	if (!button.isValid() || !lid.isValid() || !timeout.isValid()) {
		return false;
	}
	if (screenOffTimeout_ != timeout.value()) {
		screenOffTimeout_ = timeout.value();
		emit screenOffTimeoutChanged();
	}
	if (autoSuspend.isValid() && autoSuspendTimeout_ != autoSuspend.value()) {
		autoSuspendTimeout_ = autoSuspend.value();
		emit autoSuspendTimeoutChanged();
	}
	if (showBattery.isValid() && showBatteryPercentage_ != showBattery.value()) {
		showBatteryPercentage_ = showBattery.value();
		emit showBatteryPercentageChanged();
	}
	if (powerButtonAction_ != button.value()) {
		powerButtonAction_ = button.value();
		emit powerButtonActionChanged();
	}
	if (lidCloseAction_ != lid.value()) {
		lidCloseAction_ = lid.value();
		emit lidCloseActionChanged();
	}
	return true;
}

void PowerSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
