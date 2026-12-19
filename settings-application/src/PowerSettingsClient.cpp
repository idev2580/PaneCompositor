#include "pane/settings/PowerSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Power";
constexpr const char* interfaceName = "org.pane.Settings.Power";

} // namespace

PowerSettingsClient::PowerSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("PowerButtonActionChanged"), this,
		SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("LidCloseActionChanged"), this,
		SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&PowerSettingsClient::onServiceOwnerChanged);
	refresh();
}

void PowerSettingsClient::refresh() {
	setAvailable(queryDaemon());
}

bool PowerSettingsClient::setPowerButtonAction(const QString& action) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetPowerButtonAction"), action);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool PowerSettingsClient::setLidCloseAction(const QString& action) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetLidCloseAction"), action);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

void PowerSettingsClient::onDaemonChanged() {
	refresh();
}

void PowerSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool PowerSettingsClient::queryDaemon() {
	const QDBusReply<QString> button =
		iface_->call(QStringLiteral("GetPowerButtonAction"));
	const QDBusReply<QString> lid =
		iface_->call(QStringLiteral("GetLidCloseAction"));
	if (!button.isValid() || !lid.isValid()) {
		return false;
	}
	if (powerButtonAction_ != button.value()) {
		powerButtonAction_ = button.value();
		emit powerButtonActionChanged();
	}
	if (lidCloseAction_ != lid.value()) {
		lidCloseAction_ = lid.value();
		emit lidCloseActionChanged();
	}
	return true;
}

void PowerSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
