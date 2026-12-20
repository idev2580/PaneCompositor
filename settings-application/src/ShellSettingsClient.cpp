#include "pane/settings/ShellSettingsClient.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>

namespace pane::settings {
namespace {

constexpr const char* serviceName = "org.pane.Settings";
constexpr const char* objectPath = "/org/pane/Settings/Shell";
constexpr const char* interfaceName = "org.pane.Settings.Shell";

} // namespace

ShellSettingsClient::ShellSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("BarPositionChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("BarMonitorsChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("ColorSchemeChanged"), this, SLOT(onDaemonChanged()));
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("MainColorChanged"), this, SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&ShellSettingsClient::onServiceOwnerChanged);
	refresh();
}

void ShellSettingsClient::refresh() {
	if (!queryDaemon()) {
		setAvailable(false);
		return;
	}
	queryColors();
	setAvailable(true);
}

bool ShellSettingsClient::setBarPosition(const QString& position) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetBarPosition"), position);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setBarMonitors(const QString& monitors) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetBarMonitors"), monitors);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setColorScheme(const QString& scheme) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetColorScheme"), scheme);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setMainColor(const QString& color) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetMainColor"), color);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

void ShellSettingsClient::onDaemonChanged() {
	refresh();
}

void ShellSettingsClient::onServiceOwnerChanged(const QString& name,
	const QString& oldOwner, const QString& newOwner) {
	static_cast<void>(oldOwner);
	static_cast<void>(newOwner);
	if (name == QString::fromLatin1(serviceName)) {
		refresh();
	}
}

bool ShellSettingsClient::queryDaemon() {
	const QDBusReply<QString> position =
		iface_->call(QStringLiteral("GetBarPosition"));
	const QDBusReply<QString> monitors =
		iface_->call(QStringLiteral("GetBarMonitors"));
	if (!position.isValid() || !monitors.isValid()) {
		return false;
	}
	if (barPosition_ != position.value()) {
		barPosition_ = position.value();
		emit barPositionChanged();
	}
	if (barMonitors_ != monitors.value()) {
		barMonitors_ = monitors.value();
		emit barMonitorsChanged();
	}
	return true;
}

void ShellSettingsClient::queryColors() {
	// Kept apart from queryDaemon(), as in the shell: a failed colour read
	// keeps the last values and leaves the bar settings usable.
	const QDBusReply<QString> scheme =
		iface_->call(QStringLiteral("GetColorScheme"));
	if (scheme.isValid() && (scheme.value() == QStringLiteral("dark") ||
			scheme.value() == QStringLiteral("light")) &&
		colorScheme_ != scheme.value()) {
		colorScheme_ = scheme.value();
		emit colorSchemeChanged();
	}
	const QDBusReply<QString> color =
		iface_->call(QStringLiteral("GetMainColor"));
	if (color.isValid() && (color.value() == QStringLiteral("purple") ||
			color.value() == QStringLiteral("blue")) &&
		mainColor_ != color.value()) {
		mainColor_ = color.value();
		emit mainColorChanged();
	}
}

void ShellSettingsClient::setAvailable(bool available) {
	if (available_ == available) {
		return;
	}
	available_ = available;
	emit availableChanged();
}

} // namespace pane::settings
