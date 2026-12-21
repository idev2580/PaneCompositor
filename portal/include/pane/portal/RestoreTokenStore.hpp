// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>
#include <QVariantMap>

#include <cstdint>
#include <optional>

namespace pane::portal {

// Persisted grant for ScreenCast / RemoteDesktop restore_token support
// (persist_mode=1 in-memory for the session, persist_mode=2 saved to 0600 JSON).
struct RestoreTokenEntry {
	QString token;
	QString appId;
	std::uint32_t persistMode{};
	std::uint32_t devices{};
	bool hasScreenCast{};
	QString sourceKind;   // "monitor" or "window"
	QString sourceTarget; // output connector name or window app_id
	std::uint32_t cursorMode{};
	QDateTime createdAt;

	[[nodiscard]] QVariantMap toVariantMap() const;
};

class RestoreTokenStore final {
public:
	explicit RestoreTokenStore(QString filePath);

	[[nodiscard]] static QString defaultFilePath();
	bool load();
	bool save() const;

	// Issues and stores a new random token. If persistMode == 2, saves to disk.
	QString issueToken(const RestoreTokenEntry& entry);
	[[nodiscard]] std::optional<RestoreTokenEntry> lookup(
		const QString& token, const QString& appId) const;
	bool revoke(const QString& token);
	[[nodiscard]] QList<RestoreTokenEntry> listEntries() const;

private:
	QString filePath_;
	QMap<QString, RestoreTokenEntry> entries_;
};

} // namespace pane::portal
