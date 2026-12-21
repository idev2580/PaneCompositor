// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/LockSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Lock";
constexpr const char* interfaceName = "org.pane.Settings.Lock";
// pam_unix waits about 2 s after a wrong password; leave room for slow
// PAM stacks.
constexpr int pinCallTimeoutMs = 60000;

} // namespace

LockSettingsClient::LockSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	for (const char* signal :
		{"LockAfterScreenOffChanged", "LockDelayChanged", "PinSetChanged"}) {
		QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QString::fromLatin1(signal), this, SLOT(onDaemonChanged()));
	}
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&LockSettingsClient::onServiceOwnerChanged);
	refresh();
}

void LockSettingsClient::refresh() {
	setAvailable(queryDaemon());
}

bool LockSettingsClient::setLockAfterScreenOff(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetLockAfterScreenOff"), enabled);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool LockSettingsClient::setLockDelay(int seconds) {
	if (seconds < 0) {
		return false;
	}
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetLockDelay"), static_cast<uint>(seconds));
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

void LockSettingsClient::setPin(const QString& password, const QString& pin) {
	startPinCall(QStringLiteral("SetPin"), {password, pin});
}

void LockSettingsClient::removePin(const QString& password) {
	startPinCall(QStringLiteral("RemovePin"), {password});
}

void LockSettingsClient::startPinCall(
	const QString& method, const QList<QVariant>& arguments) {
	if (busy_) {
		return;
	}
	setBusy(true);
	const int previousTimeout = iface_->timeout();
	iface_->setTimeout(pinCallTimeoutMs);
	const QDBusPendingCall call =
		iface_->asyncCallWithArgumentList(method, arguments);
	iface_->setTimeout(previousTimeout);
	auto* watcher = new QDBusPendingCallWatcher{call, this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this](QDBusPendingCallWatcher* finished) {
			const QDBusPendingReply<QString> reply = *finished;
			finished->deleteLater();
			setBusy(false);
			refresh();
			Q_EMIT pinChangeFinished(reply.isError()
					? tr("Settings daemon error: %1").arg(reply.error().message())
					: reply.value());
		});
}

void LockSettingsClient::onDaemonChanged() {
	refresh();
}

void LockSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool LockSettingsClient::queryDaemon() {
	const QDBusReply<bool> enabled =
		iface_->call(QStringLiteral("GetLockAfterScreenOff"));
	const QDBusReply<uint> delay = iface_->call(QStringLiteral("GetLockDelay"));
	const QDBusReply<bool> pin = iface_->call(QStringLiteral("GetPinSet"));
	if (!enabled.isValid() || !delay.isValid() || !pin.isValid()) {
		return false;
	}
	if (lockAfterScreenOff_ != enabled.value()) {
		lockAfterScreenOff_ = enabled.value();
		emit lockAfterScreenOffChanged();
	}
	const int seconds = static_cast<int>(delay.value());
	if (lockDelay_ != seconds) {
		lockDelay_ = seconds;
		emit lockDelayChanged();
	}
	if (pinSet_ != pin.value()) {
		pinSet_ = pin.value();
		emit pinSetChanged();
	}
	return true;
}

void LockSettingsClient::setAvailable(bool available) {
	if (available_ != available) {
		available_ = available;
		emit availableChanged();
	}
}

void LockSettingsClient::setBusy(bool busy) {
	if (busy_ != busy) {
		busy_ = busy;
		emit busyChanged();
	}
}

} // namespace pane::settings
