// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/SettingsPortal.hpp"

#include "pane/portal/ColorSchemeClient.hpp"

#include <QDBusConnection>

namespace pane::portal {
namespace {

constexpr const char* appearanceNamespace = "org.freedesktop.appearance";
constexpr const char* colorSchemeKey = "color-scheme";
constexpr const char* accentColorKey = "accent-color";
constexpr const char* errorNotFound = "org.freedesktop.portal.Error.NotFound";

} // namespace

SettingsPortal::SettingsPortal(ColorSchemeClient* colors, QObject* parent)
	: QDBusAbstractAdaptor{parent}, colors_{colors} {
	registerPortalMetaTypes();
	if (colors_) {
		connect(colors_, &ColorSchemeClient::colorSchemeChanged, this,
			&SettingsPortal::onColorSchemeChanged);
		connect(colors_, &ColorSchemeClient::mainColorChanged, this,
			&SettingsPortal::onMainColorChanged);
	}
}

uint SettingsPortal::colorSchemeValue() const {
	// 0 = No preference, 1 = Prefer dark, 2 = Prefer light.
	const QString scheme =
		colors_ ? colors_->colorScheme() : QStringLiteral("dark");
	return scheme == QStringLiteral("light") ? 2U : 1U;
}

PortalAccentColor SettingsPortal::accentColorValue() const {
	const QString color =
		colors_ ? colors_->mainColor() : QStringLiteral("purple");
	if (color == QStringLiteral("blue")) {
		return {37.0 / 255.0, 99.0 / 255.0, 235.0 / 255.0};
	}
	return {124.0 / 255.0, 58.0 / 255.0, 237.0 / 255.0};
}

bool SettingsPortal::matchesNamespace(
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
		if (pattern.endsWith(QStringLiteral(".*")) ||
				pattern.endsWith(QLatin1Char('*'))) {
			const QString prefix = pattern.left(pattern.size() - 1);
			if (ns.startsWith(prefix)) {
				return true;
			}
		}
	}
	return false;
}

PortalSettingsMap SettingsPortal::ReadAll(const QStringList& namespaces) {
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

QDBusVariant SettingsPortal::Read(
	const QString& ns, const QString& key, const QDBusMessage& message) {
	if (ns == QLatin1StringView(appearanceNamespace)) {
		if (key == QLatin1StringView(colorSchemeKey)) {
			return QDBusVariant{QVariant::fromValue(colorSchemeValue())};
		}
		if (key == QLatin1StringView(accentColorKey)) {
			return QDBusVariant{QVariant::fromValue(accentColorValue())};
		}
	}
	if (message.type() == QDBusMessage::MethodCallMessage) {
		message.setDelayedReply(true);
		QDBusConnection::sessionBus().send(message.createErrorReply(
			QString::fromLatin1(errorNotFound),
			QStringLiteral("Requested setting '%1.%2' not found")
				.arg(ns, key)));
	}
	return {};
}

void SettingsPortal::onColorSchemeChanged() {
	Q_EMIT SettingChanged(QString::fromLatin1(appearanceNamespace),
		QString::fromLatin1(colorSchemeKey),
		QDBusVariant{QVariant::fromValue(colorSchemeValue())});
}

void SettingsPortal::onMainColorChanged() {
	Q_EMIT SettingChanged(QString::fromLatin1(appearanceNamespace),
		QString::fromLatin1(accentColorKey),
		QDBusVariant{QVariant::fromValue(accentColorValue())});
}

} // namespace pane::portal
