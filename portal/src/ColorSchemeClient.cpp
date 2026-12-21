// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ColorSchemeClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace pane::portal {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";

} // namespace

ColorSchemeClient::ColorSchemeClient(QObject* parent) : QObject{parent} {
	for (const char* sig : {"ColorSchemeChanged", "MainColorChanged"}) {
		QDBusConnection::sessionBus().connect(
			QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
			QString::fromLatin1(interfaceName), QString::fromLatin1(sig), this,
			SLOT(onDaemonChanged()));
	}
	if (auto* bus = QDBusConnection::sessionBus().interface()) {
		connect(bus, &QDBusConnectionInterface::serviceOwnerChanged, this,
			&ColorSchemeClient::onServiceOwnerChanged);
	}
}

void ColorSchemeClient::setValuesForTest(
	const QString& scheme, const QString& color) {
	if (scheme != colorScheme_) {
		colorScheme_ = scheme;
		Q_EMIT colorSchemeChanged();
	}
	if (color != mainColor_) {
		mainColor_ = color;
		Q_EMIT mainColorChanged();
	}
}

void ColorSchemeClient::refresh() {
	read(QStringLiteral("GetColorScheme"));
	read(QStringLiteral("GetMainColor"));
}

void ColorSchemeClient::read(const QString& method) {
	const QDBusMessage msg = QDBusMessage::createMethodCall(
		QString::fromLatin1(serviceName), QString::fromLatin1(objectPath),
		QString::fromLatin1(interfaceName), method);
	auto* watcher = new QDBusPendingCallWatcher{
		QDBusConnection::sessionBus().asyncCall(msg), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, method](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			const QDBusPendingReply<QString> reply = *call;
			if (reply.isError()) {
				return;
			}
			const QString value = reply.value();
			if (method == QStringLiteral("GetColorScheme")) {
				if ((value == QStringLiteral("dark") ||
						value == QStringLiteral("light")) &&
						value != colorScheme_) {
					colorScheme_ = value;
					Q_EMIT colorSchemeChanged();
				}
			} else if ((value == QStringLiteral("purple") ||
						   value == QStringLiteral("blue")) &&
					value != mainColor_) {
				mainColor_ = value;
				Q_EMIT mainColorChanged();
			}
		});
}

void ColorSchemeClient::onDaemonChanged() {
	refresh();
}

void ColorSchemeClient::onServiceOwnerChanged(
	const QString& name, const QString&, const QString& newOwner) {
	if (name == QString::fromLatin1(serviceName) && !newOwner.isEmpty()) {
		refresh();
	}
}

} // namespace pane::portal
