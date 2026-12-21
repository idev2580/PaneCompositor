// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/portal/PortalTypes.hpp"

#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QString>
#include <QStringList>

namespace pane::portal {

class ColorSchemeClient;

// Implements org.freedesktop.impl.portal.Settings on /org/freedesktop/portal/desktop
// under org.freedesktop.impl.portal.desktop.pane.
class SettingsPortal final : public QDBusAbstractAdaptor {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Settings")
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	SettingsPortal(ColorSchemeClient* colors, QObject* parent);

	[[nodiscard]] uint version() const { return 1U; }
	[[nodiscard]] uint colorSchemeValue() const;
	[[nodiscard]] PortalAccentColor accentColorValue() const;
	[[nodiscard]] static bool matchesNamespace(
		const QString& ns, const QStringList& patterns);

public Q_SLOTS:
	PortalSettingsMap ReadAll(const QStringList& namespaces);
	QDBusVariant Read(
		const QString& ns, const QString& key, const QDBusMessage& message);

Q_SIGNALS:
	void SettingChanged(
		const QString& ns, const QString& key, const QDBusVariant& value);

private Q_SLOTS:
	void onColorSchemeChanged();
	void onMainColorChanged();

private:
	ColorSchemeClient* colors_{};
};

} // namespace pane::portal
