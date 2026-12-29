// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/InputSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QVariantMap>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Inputs";
constexpr const char* interfaceName = "org.pane.Settings.Inputs";

} // namespace

InputSettingsClient::InputSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TapToClickChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("TouchpadNaturalScrollChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("MouseNaturalScrollChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("VirtualKeyboardChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("KeyRemapsChanged"), this, SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&InputSettingsClient::onServiceOwnerChanged);
	refresh();
}

void InputSettingsClient::refresh() {
	if (!queryDaemon()) {
		setAvailable(false);
		return;
	}
	queryVirtualKeyboards();
	queryKeyRemaps();
	setAvailable(true);
}

bool InputSettingsClient::setTapToClick(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetTapToClick"), enabled);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool InputSettingsClient::setTouchpadNaturalScroll(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetTouchpadNaturalScroll"), enabled);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool InputSettingsClient::setMouseNaturalScroll(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetMouseNaturalScroll"), enabled);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool InputSettingsClient::setVirtualKeyboard(const QString& desktopPath) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetVirtualKeyboard"), desktopPath);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool InputSettingsClient::setKeyRemaps(const QVariantMap& remaps) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetKeyRemaps"), remaps);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool InputSettingsClient::addKeyRemap(
	const QString& fromKey, const QString& toKeysym) {
	if (fromKey.isEmpty() || toKeysym.isEmpty()) {
		return false;
	}
	QVariantMap next = keyRemaps_;
	next.insert(fromKey, toKeysym);
	return setKeyRemaps(next);
}

bool InputSettingsClient::removeKeyRemap(const QString& fromKey) {
	if (!keyRemaps_.contains(fromKey)) {
		return false;
	}
	QVariantMap next = keyRemaps_;
	next.remove(fromKey);
	return setKeyRemaps(next);
}

void InputSettingsClient::onDaemonChanged() {
	refresh();
}

void InputSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool InputSettingsClient::queryDaemon() {
	const QDBusReply<bool> tapToClick =
		iface_->call(QStringLiteral("GetTapToClick"));
	if (!tapToClick.isValid()) {
		return false;
	}
	if (tapToClick_ != tapToClick.value()) {
		tapToClick_ = tapToClick.value();
		emit tapToClickChanged();
	}
	const QDBusReply<bool> touchpadNaturalScroll =
		iface_->call(QStringLiteral("GetTouchpadNaturalScroll"));
	if (touchpadNaturalScroll.isValid() && touchpadNaturalScroll_ != touchpadNaturalScroll.value()) {
		touchpadNaturalScroll_ = touchpadNaturalScroll.value();
		emit touchpadNaturalScrollChanged();
	}
	const QDBusReply<bool> mouseNaturalScroll =
		iface_->call(QStringLiteral("GetMouseNaturalScroll"));
	if (mouseNaturalScroll.isValid() && mouseNaturalScroll_ != mouseNaturalScroll.value()) {
		mouseNaturalScroll_ = mouseNaturalScroll.value();
		emit mouseNaturalScrollChanged();
	}
	return true;
}

void InputSettingsClient::queryVirtualKeyboards() {
	const QDBusReply<QString> current =
		iface_->call(QStringLiteral("GetVirtualKeyboard"));
	if (current.isValid() && virtualKeyboard_ != current.value()) {
		virtualKeyboard_ = current.value();
		emit virtualKeyboardChanged();
	}
	const QDBusReply<QList<QVariantMap>> available =
		iface_->call(QStringLiteral("ListVirtualKeyboards"));
	if (available.isValid()) {
		QVariantList next;
		next.reserve(available.value().size());
		for (const QVariantMap& entry : available.value()) {
			next.append(entry);
		}
		if (virtualKeyboards_ != next) {
			virtualKeyboards_ = next;
			emit virtualKeyboardsChanged();
		}
	}
}

void InputSettingsClient::queryKeyRemaps() {
	const QDBusReply<QVariantMap> remaps =
		iface_->call(QStringLiteral("GetKeyRemaps"));
	if (remaps.isValid() && keyRemaps_ != remaps.value()) {
		keyRemaps_ = remaps.value();
		emit keyRemapsChanged();
	}
}

void InputSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
