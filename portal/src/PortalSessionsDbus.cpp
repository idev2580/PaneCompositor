// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PortalSessionsDbus.hpp"

#include "pane/portal/SessionManager.hpp"

namespace pane::portal {

PortalSessionsDbus::PortalSessionsDbus(
	SessionManager& sessions, QObject* parent)
	: QObject{parent}, sessions_{sessions} {
	registerPortalMetaTypes();
	connect(&sessions_, &SessionManager::activeSessionsChanged, this,
		&PortalSessionsDbus::ActiveSessionsChanged);
}

VariantMapList PortalSessionsDbus::ListActiveSessions() const {
	return sessions_.activeSessionSummaries();
}

bool PortalSessionsDbus::StopSession(const QString& id) {
	return sessions_.stopSession(id);
}

bool PortalSessionsDbus::StopAllSessions() {
	return sessions_.stopAllSessions();
}

VariantMapList PortalSessionsDbus::ListRestoreTokens() const {
	VariantMapList list;
	for (const RestoreTokenEntry& entry : sessions_.tokenStore().listEntries()) {
		list.append(entry.toVariantMap());
	}
	return list;
}

bool PortalSessionsDbus::RevokeRestoreToken(const QString& token) {
	return sessions_.tokenStore().revoke(token);
}

} // namespace pane::portal
