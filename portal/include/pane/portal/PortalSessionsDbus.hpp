// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/portal/PortalTypes.hpp"

#include <QObject>
#include <QString>

namespace pane::portal {

class SessionManager;

// Exposes org.pane.Portal.Sessions at /org/pane/Portal/Sessions so pane-shell's
// TopBar can show active ScreenCast/RemoteDesktop sessions, stop them
// immediately, and revoke saved restore tokens.
class PortalSessionsDbus final : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Portal.Sessions")

public:
	static constexpr const char* serviceName = "org.pane.Portal";
	static constexpr const char* objectPath = "/org/pane/Portal/Sessions";

	explicit PortalSessionsDbus(
		SessionManager& sessions, QObject* parent = nullptr);

public Q_SLOTS:
	VariantMapList ListActiveSessions() const;
	bool StopSession(const QString& id);
	bool StopAllSessions();
	VariantMapList ListRestoreTokens() const;
	bool RevokeRestoreToken(const QString& token);

Q_SIGNALS:
	void ActiveSessionsChanged();

private:
	SessionManager& sessions_;
};

} // namespace pane::portal
