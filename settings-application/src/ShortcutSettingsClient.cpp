// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/ShortcutSettingsClient.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shortcuts";
constexpr const char* interfaceName = "org.pane.Settings.Shortcuts";

QStringList toKeyList(const QVariant& value) {
	if (value.canConvert<QDBusArgument>()) {
		return qdbus_cast<QStringList>(value.value<QDBusArgument>());
	}
	return value.toStringList();
}

} // namespace

ShortcutSettingsClient::ShortcutSettingsClient(QObject* parent)
	: QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection bus = QDBusConnection::sessionBus();
	bus.connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ShortcutsChanged"), this, SLOT(onShortcutsChanged()));
	bus.connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("Captured"), this, SLOT(onCaptured(QString)));
	connect(bus.interface(), &QDBusConnectionInterface::serviceOwnerChanged,
		this, &ShortcutSettingsClient::onServiceOwnerChanged);
	refresh();
}

void ShortcutSettingsClient::refresh() {
	const QDBusReply<QList<QVariantMap>> reply =
		iface_->call(QStringLiteral("GetShortcuts"));
	if (!reply.isValid()) {
		setAvailable(false);
		return;
	}
	QVariantList shortcuts;
	for (QVariantMap action : reply.value()) {
		// QML reads these as JS arrays only when they are QStringList.
		action.insert(QStringLiteral("default_keys"),
			toKeyList(action.value(QStringLiteral("default_keys"))));
		action.insert(QStringLiteral("keys"),
			toKeyList(action.value(QStringLiteral("keys"))));
		shortcuts.append(action);
	}
	if (shortcuts_ != shortcuts) {
		shortcuts_ = shortcuts;
		emit shortcutsChanged();
	}
	// An empty list means the daemon answered but the compositor did not.
	setAvailable(!shortcuts_.isEmpty());
}

bool ShortcutSettingsClient::setShortcuts(const QVariantMap& changes) {
	QVariantMap wire;
	for (auto it = changes.constBegin(); it != changes.constEnd(); ++it) {
		wire.insert(it.key(), it.value().toStringList());
	}
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetShortcuts"), wire);
	const bool ok = reply.isValid() && reply.value();
	if (!ok) {
		qWarning() << "SetShortcuts refused:"
				   << (reply.isValid() ? QStringLiteral("rejected")
									   : reply.error().message());
	}
	refresh();
	return ok;
}

bool ShortcutSettingsClient::resetShortcut(const QString& id) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("ResetShortcut"), id);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShortcutSettingsClient::startCapture() {
	const QDBusReply<bool> reply = iface_->call(QStringLiteral("StartCapture"));
	const bool ok = reply.isValid() && reply.value();
	setCapturing(ok);
	return ok;
}

void ShortcutSettingsClient::cancelCapture() {
	iface_->call(QStringLiteral("CancelCapture"));
	endCapture();
}

void ShortcutSettingsClient::endCapture() {
	// The daemon's Captured("") for this cancel arrives after capturing_ is
	// already false and is ignored, so report the cancel here.
	if (capturing_) {
		setCapturing(false);
		emit captured(QString{});
	}
}

void ShortcutSettingsClient::onShortcutsChanged() {
	refresh();
}

void ShortcutSettingsClient::onCaptured(const QString& key) {
	if (!capturing_) {
		return;
	}
	setCapturing(false);
	emit captured(key);
}

void ShortcutSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		endCapture();
		refresh();
	}
}

void ShortcutSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

void ShortcutSettingsClient::setCapturing(bool capturing) {
	if (capturing_ == capturing) {
		return;
	}
	capturing_ = capturing;
	emit capturingChanged();
}

} // namespace pane::settings
