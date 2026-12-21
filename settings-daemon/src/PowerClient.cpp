// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PowerClient.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor.Power";
constexpr const char* objectPath = "/org/pane/Compositor/Power";
constexpr const char* interfaceName = "org.pane.Compositor.Power";

} // namespace

PowerClient::PowerClient(QObject* parent) : QObject{parent} {}

bool PowerClient::setPowerButtonAction(const QString& action) {
	return call("SetPowerButtonAction", action);
}

bool PowerClient::setLidCloseAction(const QString& action) {
	return call("SetLidCloseAction", action);
}

bool PowerClient::setScreenOffTimeout(uint seconds) {
	return call("SetScreenOffTimeout", QVariant::fromValue(seconds));
}

bool PowerClient::setAutoSuspendTimeout(uint seconds) {
	return call("SetAutoSuspendTimeout", QVariant::fromValue(seconds));
}

bool PowerClient::call(const char* method, const QVariant& argument) {
	// A plain method call, not QDBusInterface: that introspects the
	// compositor synchronously, and the daemon is constructed while the
	// compositor waits for it without serving its bus (see commit
	// 6d941f9 for CompositorClient/InputClient).
	QDBusMessage message = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), QString::fromLatin1(method));
	message << argument;
	const QDBusReply<bool> reply =
		QDBusConnection::sessionBus().call(message);
	if (!reply.isValid()) {
		qWarning() << method << "failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
