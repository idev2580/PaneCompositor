// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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

bool isValidWallpaperType(const QString& type) {
	return type == QStringLiteral("color") || type == QStringLiteral("image");
}

bool isValidWallpaperColor(const QString& color) {
	if (color.size() != 7 || color[0] != QLatin1Char('#')) {
		return false;
	}
	for (qsizetype i = 1; i < color.size(); ++i) {
		const ushort code = color[i].unicode();
		const bool hex = (code >= '0' && code <= '9') ||
			(code >= 'a' && code <= 'f') || (code >= 'A' && code <= 'F');
		if (!hex) {
			return false;
		}
	}
	return true;
}

bool isValidWallpaperFit(const QString& fit) {
	return fit == QStringLiteral("cover") || fit == QStringLiteral("contain") ||
		fit == QStringLiteral("stretch") || fit == QStringLiteral("center") ||
		fit == QStringLiteral("tile");
}

} // namespace

ShellSettingsClient::ShellSettingsClient(QObject* parent) : QObject{parent} {
	iface_ = new QDBusInterface{QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QDBusConnection::sessionBus(), this};
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("PanelTransparencyChanged"), this, SLOT(onDaemonChanged()));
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
	QDBusConnection::sessionBus().connect(QString::fromLatin1(serviceName),
		QString::fromLatin1(objectPath), QString::fromLatin1(interfaceName),
		QStringLiteral("WallpaperChanged"), this, SLOT(onDaemonChanged()));
	connect(QDBusConnection::sessionBus().interface(),
		&QDBusConnectionInterface::serviceOwnerChanged, this,
		&ShellSettingsClient::onServiceOwnerChanged);
	refresh();
}

QUrl ShellSettingsClient::wallpaperSource() const {
	return wallpaperPath_.isEmpty() ? QUrl{} : QUrl::fromLocalFile(wallpaperPath_);
}

void ShellSettingsClient::refresh() {
	if (!queryDaemon()) {
		setAvailable(false);
		return;
	}
	queryColors();
	queryWallpaper();
	const QDBusReply<QVariantMap> panels = iface_->call(QStringLiteral("GetPanelTransparency"));
	if (panels.isValid() && transparency_ != panels.value()) {
		transparency_ = panels.value();
		Q_EMIT transparencyChanged();
	}
	setAvailable(true);
}

bool ShellSettingsClient::setTransparency(const QString& panel, int percent) {
	const QDBusReply<bool> reply = iface_->call(
		QStringLiteral("SetPanelTransparency"), panel, percent);
	return reply.isValid() && reply.value();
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

bool ShellSettingsClient::setWallpaperType(const QString& type) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetWallpaperType"), type);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setWallpaperPath(const QString& path) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetWallpaperPath"), path);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setWallpaperUrl(const QUrl& url) {
	return setWallpaperPath(
		url.isLocalFile() ? url.toLocalFile() : url.toString());
}

bool ShellSettingsClient::setWallpaperColor(const QString& color) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetWallpaperColor"), color);
	const bool ok = reply.isValid() && reply.value();
	refresh();
	return ok;
}

bool ShellSettingsClient::setWallpaperFit(const QString& fit) {
	const QDBusReply<bool> reply =
		iface_->call(QStringLiteral("SetWallpaperFit"), fit);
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

void ShellSettingsClient::queryWallpaper() {
	bool changed = false;
	const QDBusReply<QString> type =
		iface_->call(QStringLiteral("GetWallpaperType"));
	if (type.isValid() && isValidWallpaperType(type.value()) &&
		wallpaperType_ != type.value()) {
		wallpaperType_ = type.value();
		changed = true;
	}
	const QDBusReply<QString> path =
		iface_->call(QStringLiteral("GetWallpaperPath"));
	if (path.isValid() && wallpaperPath_ != path.value()) {
		wallpaperPath_ = path.value();
		changed = true;
	}
	const QDBusReply<QString> color =
		iface_->call(QStringLiteral("GetWallpaperColor"));
	if (color.isValid() && isValidWallpaperColor(color.value())) {
		const QString normalized = color.value().toLower();
		if (wallpaperColor_ != normalized) {
			wallpaperColor_ = normalized;
			changed = true;
		}
	}
	const QDBusReply<QString> fit =
		iface_->call(QStringLiteral("GetWallpaperFit"));
	if (fit.isValid() && isValidWallpaperFit(fit.value()) &&
		wallpaperFit_ != fit.value()) {
		wallpaperFit_ = fit.value();
		changed = true;
	}
	if (changed) {
		emit wallpaperChanged();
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
