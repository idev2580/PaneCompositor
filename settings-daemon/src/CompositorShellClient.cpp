// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/CompositorShellClient.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* serviceName = "org.pane.Compositor";
constexpr const char* objectPath = "/org/pane/Compositor/Shell";
constexpr const char* interfaceName = "org.pane.Compositor.Shell";

} // namespace

CompositorShellClient::CompositorShellClient(QObject* parent)
	: QObject{parent} {}

void CompositorShellClient::setColorScheme(const QString& scheme) {
	send(QStringLiteral("SetColorScheme"), scheme);
}

void CompositorShellClient::setMainColor(const QString& color) {
	send(QStringLiteral("SetMainColor"), color);
}

void CompositorShellClient::send(const QString& method, const QString& value) {
	// A plain message rather than QDBusInterface: no blocking introspection
	// of the compositor on first use.
	QDBusMessage message = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), method);
	message << value;
	auto* watcher = new QDBusPendingCallWatcher{
		QDBusConnection::sessionBus().asyncCall(message), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[method, value](QDBusPendingCallWatcher* call) {
			const QDBusPendingReply<bool> reply = *call;
			if (reply.isError())
				qWarning() << method << "failed:" << reply.error().message();
			else if (!reply.value())
				qWarning() << method << "rejected" << value;
			call->deleteLater();
		});
}

} // namespace pane::daemon
