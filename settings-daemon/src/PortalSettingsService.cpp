// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PortalSettingsService.hpp"

#include "pane/daemon/ShellService.hpp"

#include <QDBusMetaType>

namespace pane::daemon {
namespace {

constexpr const char* appearanceNamespace = "org.freedesktop.appearance";
constexpr const char* colorSchemeKey = "color-scheme";
constexpr const char* accentColorKey = "accent-color";
constexpr const char* errorNotFound = "org.freedesktop.portal.Error.NotFound";

} // namespace

QDBusArgument& operator<<(QDBusArgument& arg, const PortalAccentColor& color) {
	arg.beginStructure();
	arg << color.r << color.g << color.b;
	arg.endStructure();
	return arg;
}

const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalAccentColor& color) {
	arg.beginStructure();
	arg >> color.r >> color.g >> color.b;
	arg.endStructure();
	return arg;
}

void PortalSettingsService::registerMetaTypes() {
	qDBusRegisterMetaType<PortalAccentColor>();
	qDBusRegisterMetaType<PortalSettingsMap>();
}

PortalSettingsService::PortalSettingsService(
	ShellService* shellService, QObject* parent)
	: QObject{parent}, shellService_{shellService} {
	registerMetaTypes();
	if (shellService_) {
		connect(shellService_, &ShellService::ColorSchemeChanged, this,
			&PortalSettingsService::onColorSchemeChanged);
		connect(shellService_, &ShellService::MainColorChanged, this,
			&PortalSettingsService::onMainColorChanged);
	}
}

uint PortalSettingsService::colorSchemeValue() const {
	// org.freedesktop.appearance color-scheme:
	// 0 = No preference, 1 = Prefer dark, 2 = Prefer light.
	const QString scheme = shellService_ ? shellService_->GetColorScheme()
										 : QStringLiteral("dark");
	return scheme == QStringLiteral("light") ? 2U : 1U;
}

PortalAccentColor PortalSettingsService::accentColorValue() const {
	// Matches shell/ui/Theme.qml accent roles (#7c3aed purple, #2563eb blue).
	const QString color = shellService_ ? shellService_->GetMainColor()
										: QStringLiteral("purple");
	if (color == QStringLiteral("blue")) {
		return {37.0 / 255.0, 99.0 / 255.0, 235.0 / 255.0};
	}
	return {124.0 / 255.0, 58.0 / 255.0, 237.0 / 255.0};
}

bool PortalSettingsService::matchesNamespace(
	const QString& ns, const QStringList& patterns) {
	if (patterns.isEmpty()) {
		return true;
	}
	for (const QString& pattern : patterns) {
		if (pattern.isEmpty() || pattern == QStringLiteral("*")) {
			return true;
		}
		if (pattern == ns) {
			return true;
		}
		if (pattern.endsWith(QStringLiteral(".*"))) {
			const QString prefix = pattern.left(pattern.size() - 1);
			if (ns.startsWith(prefix)) {
				return true;
			}
		} else if (pattern.endsWith(QLatin1Char('*'))) {
			const QString prefix = pattern.left(pattern.size() - 1);
			if (ns.startsWith(prefix)) {
				return true;
			}
		}
	}
	return false;
}

PortalSettingsMap PortalSettingsService::ReadAll(const QStringList& namespaces) {
	PortalSettingsMap result;
	const QString appearance = QString::fromLatin1(appearanceNamespace);
	if (matchesNamespace(appearance, namespaces)) {
		QVariantMap values;
		values.insert(QString::fromLatin1(colorSchemeKey), colorSchemeValue());
		values.insert(QString::fromLatin1(accentColorKey),
			QVariant::fromValue(accentColorValue()));
		result.insert(appearance, values);
	}
	return result;
}

QDBusVariant PortalSettingsService::Read(const QString& ns, const QString& key) {
	if (ns == QLatin1StringView(appearanceNamespace)) {
		if (key == QLatin1StringView(colorSchemeKey)) {
			return QDBusVariant{QVariant::fromValue(colorSchemeValue())};
		}
		if (key == QLatin1StringView(accentColorKey)) {
			return QDBusVariant{QVariant::fromValue(accentColorValue())};
		}
	}
	if (calledFromDBus()) {
		sendErrorReply(QString::fromLatin1(errorNotFound),
			QStringLiteral("Requested setting '%1.%2' not found").arg(ns, key));
	}
	return {};
}

void PortalSettingsService::onColorSchemeChanged() {
	emit SettingChanged(QString::fromLatin1(appearanceNamespace),
		QString::fromLatin1(colorSchemeKey),
		QDBusVariant{QVariant::fromValue(colorSchemeValue())});
}

void PortalSettingsService::onMainColorChanged() {
	emit SettingChanged(QString::fromLatin1(appearanceNamespace),
		QString::fromLatin1(accentColorKey),
		QDBusVariant{QVariant::fromValue(accentColorValue())});
}

} // namespace pane::daemon
