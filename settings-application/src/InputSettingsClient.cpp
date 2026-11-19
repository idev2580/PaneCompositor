#include "pane/settings/InputSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>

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
	setAvailable(true);
}

bool InputSettingsClient::setTapToClick(bool enabled) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetTapToClick"), enabled);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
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
	return true;
}

void InputSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
