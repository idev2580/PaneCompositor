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

// Implements org.freedesktop.impl.portal.Screenshot (version 3).
class ScreenshotPortal final : public QDBusAbstractAdaptor {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Screenshot")
	Q_PROPERTY(uint AvailableTargets READ availableTargets CONSTANT)
	Q_PROPERTY(uint version READ version CONSTANT)

public:
	ScreenshotPortal(SessionManager& sessions,
		ConsentDialogController& consent, QObject* parent);

	// 1 = Screen, 2 = Window, 8 = Active Window.
	[[nodiscard]] uint availableTargets() const { return 1U | 2U | 8U; }
	[[nodiscard]] uint version() const { return 3U; }

public Q_SLOTS:
	uint Screenshot(const QDBusObjectPath& handle, const QString& appId,
		const QString& parentWindow, const QVariantMap& options,
		const QDBusMessage& message, QVariantMap& results);
	uint PickColor(const QDBusObjectPath& handle, const QString& appId,
		const QString& parentWindow, const QVariantMap& options,
		const QDBusMessage& message, QVariantMap& results);

private:
	void captureAndReply(const QDBusMessage& message,
		const QString& sourceKind, const QString& target);
	[[nodiscard]] static QString saveScreenshotImage(const QImage& image);

	SessionManager& sessions_;
	ConsentDialogController& consent_;
};

} // namespace pane::portal
