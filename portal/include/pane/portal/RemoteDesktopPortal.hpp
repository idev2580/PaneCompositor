// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QString>
#include <QVariantMap>

namespace pane::portal {

class ConsentDialogController;
class PortalSession;
class SessionManager;

// Implements org.freedesktop.impl.portal.RemoteDesktop (version 2), including
// combined ScreenCast + RemoteDesktop single-session consent, restore_data /
// restore_token persistence, ConnectToEIS (libeis), and legacy Notify* relays.
class RemoteDesktopPortal final : public QDBusAbstractAdaptor {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.RemoteDesktop")
	Q_PROPERTY(uint AvailableDeviceTypes READ availableDeviceTypes CONSTANT)
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	RemoteDesktopPortal(SessionManager& sessions,
		ConsentDialogController& consent, QObject* parent);

	// 1 = Keyboard, 2 = Pointer, 4 = Touch.
	[[nodiscard]] uint availableDeviceTypes() const { return 1U | 2U | 4U; }
	[[nodiscard]] uint version() const { return 2U; }

public Q_SLOTS:
	uint CreateSession(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QVariantMap& options, QVariantMap& results);
	uint SelectDevices(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QVariantMap& options, QVariantMap& results);
	uint Start(const QDBusObjectPath& handle,
		const QDBusObjectPath& sessionHandle, const QString& appId,
		const QString& parentWindow, const QVariantMap& options,
		const QDBusMessage& message, QVariantMap& results);
	QDBusUnixFileDescriptor ConnectToEIS(const QDBusObjectPath& sessionHandle,
		const QString& appId, const QVariantMap& options,
		const QDBusMessage& message);

	void NotifyPointerMotion(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, double dx, double dy);
	void NotifyPointerMotionAbsolute(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, uint stream, double x, double y);
	void NotifyPointerButton(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, int button, uint state);
	void NotifyPointerAxis(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, double dx, double dy);
	void NotifyPointerAxisDiscrete(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, uint axis, int steps);
	void NotifyKeyboardKeycode(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, int keycode, uint state);
	void NotifyKeyboardKeysym(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, int keysym, uint state);
	void NotifyTouchDown(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, uint stream, uint slot, double x, double y);
	void NotifyTouchMotion(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, uint stream, uint slot, double x, double y);
	void NotifyTouchUp(const QDBusObjectPath& sessionHandle,
		const QVariantMap& options, uint slot);

private:
	[[nodiscard]] static QString extractRestoreToken(
		const QVariantMap& options);
	[[nodiscard]] QString outputForStream(
		const PortalSession& session, uint nodeId) const;

	SessionManager& sessions_;
	ConsentDialogController& consent_;
};

} // namespace pane::portal
