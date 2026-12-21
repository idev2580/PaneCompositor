// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/PortalStatusControl.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QVariantMap>

namespace pane::shell {
namespace {

constexpr const char* serviceName = "org.pane.Portal";
constexpr const char* objectPath = "/org/pane/Portal/Sessions";
constexpr const char* interfaceName = "org.pane.Portal.Sessions";

} // namespace

PortalStatusControl::PortalStatusControl(QObject* parent) : QObject{parent} {
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ActiveSessionsChanged"), this,
		SLOT(onActiveSessionsChanged()));
	if (auto* bus = QDBusConnection::sessionBus().interface()) {
		connect(bus, &QDBusConnectionInterface::serviceOwnerChanged, this,
			&PortalStatusControl::onServiceOwnerChanged);
	}
	refresh();
}

void PortalStatusControl::setSessionsForTest(const QVariantList& sessions) {
	applySessions(sessions);
}

void PortalStatusControl::applySessions(const QVariantList& list) {
	sessions_ = list;
	bool cast = false;
	bool remote = false;
	for (const QVariant& item : sessions_) {
		const QVariantMap map = item.toMap();
		if (map.value(QStringLiteral("screencast")).toBool()) {
			cast = true;
		}
		if (map.value(QStringLiteral("remote_desktop")).toBool()) {
			remote = true;
		}
	}
	hasScreenCast_ = cast;
	hasRemoteDesktop_ = remote;
	Q_EMIT changed();
}

void PortalStatusControl::refresh() {
	const QDBusMessage msg = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName),
		QStringLiteral("ListActiveSessions"));
	auto* watcher = new QDBusPendingCallWatcher{
		QDBusConnection::sessionBus().asyncCall(msg), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			const QDBusMessage reply = call->reply();
			if (reply.type() != QDBusMessage::ReplyMessage ||
					reply.arguments().isEmpty()) {
				applySessions({});
				return;
			}
			QVariantList list;
			const QVariant first = reply.arguments().at(0);
			if (first.canConvert<QDBusArgument>()) {
				const auto arg = first.value<QDBusArgument>();
				arg.beginArray();
				while (!arg.atEnd()) {
					QVariantMap entry;
					arg >> entry;
					list.append(entry);
				}
				arg.endArray();
			}
			applySessions(list);
		});
}

void PortalStatusControl::stopSession(const QString& id) {
	QDBusMessage msg = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), QStringLiteral("StopSession"));
	msg << id;
	QDBusConnection::sessionBus().asyncCall(msg);
}

void PortalStatusControl::stopAll() {
	const QDBusMessage msg = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), QStringLiteral("StopAllSessions"));
	QDBusConnection::sessionBus().asyncCall(msg);
}

void PortalStatusControl::onActiveSessionsChanged() {
	refresh();
}

void PortalStatusControl::onServiceOwnerChanged(
	const QString& name, const QString&, const QString& newOwner) {
	if (name != QString::fromLatin1(serviceName)) {
		return;
	}
	if (newOwner.isEmpty()) {
		applySessions({});
	} else {
		refresh();
	}
}

} // namespace pane::shell
