// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SessionClient.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor";
constexpr const char* objectPath = "/org/pane/Compositor/Session";
constexpr const char* interfaceName = "org.pane.Compositor.Session";

} // namespace

SessionClient::SessionClient(QObject* parent) : QObject{parent} {}

bool SessionClient::setLockAfterScreenOff(bool enabled, uint delaySeconds) {
	if (!iface_) {
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QDBusConnection::sessionBus(), this};
	}
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetLockAfterScreenOff"), enabled, delaySeconds);
	if (!reply.isValid()) {
		qWarning() << "SetLockAfterScreenOff failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

} // namespace pane::daemon
