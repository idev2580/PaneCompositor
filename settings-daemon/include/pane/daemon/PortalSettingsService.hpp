// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusArgument>
#include <QDBusContext>
#include <QDBusVariant>
#include <QMap>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace pane::daemon {

class ShellService;

// sRGB triple (ddd) for org.freedesktop.appearance accent-color.
struct PortalAccentColor {
	double r{};
	double g{};
	double b{};

	bool operator==(const PortalAccentColor&) const = default;
};

using PortalSettingsMap = QMap<QString, QVariantMap>;

QDBusArgument& operator<<(QDBusArgument& arg, const PortalAccentColor& color);
const QDBusArgument& operator>>(
	const QDBusArgument& arg, PortalAccentColor& color);

// Implements org.freedesktop.impl.portal.Settings at
// /org/freedesktop/portal/desktop under org.freedesktop.impl.portal.desktop.pane
// so xdg-desktop-portal exposes Pane's dark/light color scheme and accent color
// to Wayland, GTK, Qt and Flatpak applications.
class PortalSettingsService : public QObject, protected QDBusContext {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Settings")
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	static constexpr const char* serviceName =
		"org.freedesktop.impl.portal.desktop.pane";
	static constexpr const char* objectPath = "/org/freedesktop/portal/desktop";

	static void registerMetaTypes();

	explicit PortalSettingsService(
		ShellService* shellService, QObject* parent = nullptr);

	[[nodiscard]] uint version() const { return 1U; }
	[[nodiscard]] uint colorSchemeValue() const;
	[[nodiscard]] PortalAccentColor accentColorValue() const;
	[[nodiscard]] static bool matchesNamespace(
		const QString& ns, const QStringList& patterns);

public slots:
	PortalSettingsMap ReadAll(const QStringList& namespaces);
	QDBusVariant Read(const QString& ns, const QString& key);

signals:
	void SettingChanged(
		const QString& ns, const QString& key, const QDBusVariant& value);

private slots:
	void onColorSchemeChanged();
	void onMainColorChanged();

private:
	ShellService* shellService_;
};

} // namespace pane::daemon

Q_DECLARE_METATYPE(pane::daemon::PortalAccentColor)
Q_DECLARE_METATYPE(pane::daemon::PortalSettingsMap)
