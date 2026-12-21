// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QString>
#include <QVariantMap>

namespace pane::portal {

class ConsentDialogController;
class SessionManager;

// Implements org.freedesktop.impl.portal.ScreenCast (version 5).
// Supports both standalone ScreenCast sessions and combined RemoteDesktop +
// ScreenCast sessions sharing a single PortalSession.
class ScreenCastPortal final : public QDBusAbstractAdaptor {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.ScreenCast")
	Q_PROPERTY(uint AvailableSourceTypes READ availableSourceTypes CONSTANT)
	Q_PROPERTY(uint AvailableCursorModes READ availableCursorModes CONSTANT)
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	ScreenCastPortal(SessionManager& sessions,
		ConsentDialogController& consent, QObject* parent);

	// 1 = Monitor, 2 = Window.
	[[nodiscard]] uint availableSourceTypes() const { return 1U | 2U; }
	// 1 = Hidden, 2 = Embedded.
	[[nodiscard]] uint availableCursorModes() const { return 1U | 2U; }
	[[nodiscard]] uint version() const { return 5U; }

public Q_SLOTS:
	uint CreateSession(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QVariantMap& options, QVariantMap& results);
	uint SelectSources(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QVariantMap& options, QVariantMap& results);
	uint Start(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QString& parentWindow, const QVariantMap& options,
		const QDBusMessage& message, QVariantMap& results);

private:
	[[nodiscard]] static QString extractRestoreToken(
		const QVariantMap& options);

	SessionManager& sessions_;
	ConsentDialogController& consent_;
};

} // namespace pane::portal
