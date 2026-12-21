// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ShortcutClient.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor";
constexpr const char* objectPath = "/org/pane/Compositor/Shortcuts";
constexpr const char* interfaceName = "org.pane.Compositor.Shortcuts";

} // namespace

ShortcutClient::ShortcutClient(QObject* parent) : QObject{parent} {}

void ShortcutClient::subscribe() {
	if (!iface_) {
		iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
			QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
			QDBusConnection::sessionBus(), this};
	}
	QDBusConnection bus = QDBusConnection::sessionBus();
	bus.connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("Captured"), this, SIGNAL(captured(QString)));
	bus.connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ShortcutsChanged"), this, SIGNAL(shortcutsChanged()));
	qInfo() << "Startup: subscribed shortcut signals";
}

QList<QVariantMap> ShortcutClient::listActions(bool* ok) {
	const QDBusReply<QList<QVariantMap>> reply =
		iface_->call(QStringLiteral("ListActions"));
	if (!reply.isValid()) {
		qWarning() << "ListActions failed:" << reply.error().message();
		if (ok) {
			*ok = false;
		}
		return {};
	}
	if (ok) {
		*ok = true;
	}
	return reply.value();
}

bool ShortcutClient::setOverrides(const QMap<QString, QStringList>& overrides) {
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetOverrides"), QVariant::fromValue(overrides));
	if (!reply.isValid()) {
		qWarning() << "SetOverrides failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

bool ShortcutClient::startCapture() {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("StartCapture"));
	if (!reply.isValid()) {
		qWarning() << "StartCapture failed:" << reply.error().message();
		return false;
	}
	return reply.value();
}

void ShortcutClient::cancelCapture() {
	const QDBusReply<void> reply =
		iface_->call(QStringLiteral("CancelCapture"));
	if (!reply.isValid()) {
		qWarning() << "CancelCapture failed:" << reply.error().message();
	}
}

} // namespace pane::daemon
