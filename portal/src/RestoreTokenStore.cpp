// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/RestoreTokenStore.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace pane::portal {

QVariantMap RestoreTokenEntry::toVariantMap() const {
	QVariantMap map;
	map.insert(QStringLiteral("token"), token);
	map.insert(QStringLiteral("app_id"), appId);
	map.insert(QStringLiteral("persist_mode"), persistMode);
	map.insert(QStringLiteral("devices"), devices);
	map.insert(QStringLiteral("has_screencast"), hasScreenCast);
	map.insert(QStringLiteral("source_kind"), sourceKind);
	map.insert(QStringLiteral("source_target"), sourceTarget);
	map.insert(QStringLiteral("cursor_mode"), cursorMode);
	map.insert(
		QStringLiteral("created_at"), createdAt.toUTC().toString(Qt::ISODate));
	return map;
}

RestoreTokenStore::RestoreTokenStore(QString filePath)
	: filePath_{std::move(filePath)} {}

QString RestoreTokenStore::defaultFilePath() {
	const QString base =
		QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
	return QDir{base}.filePath(
		QStringLiteral("pane/portal-restore-tokens.json"));
}

bool RestoreTokenStore::load() {
	entries_.clear();
	QFile file{filePath_};
	if (!file.exists()) {
		return true;
	}
	if (!file.open(QIODevice::ReadOnly)) {
		return false;
	}
	const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
	if (!doc.isObject()) {
		return false;
	}
	const QJsonArray array =
		doc.object().value(QStringLiteral("tokens")).toArray();
	for (const QJsonValue& value : array) {
		if (!value.isObject()) {
			continue;
		}
		const QJsonObject obj = value.toObject();
		RestoreTokenEntry entry;
		entry.token = obj.value(QStringLiteral("token")).toString();
		if (entry.token.isEmpty()) {
			continue;
		}
		entry.appId = obj.value(QStringLiteral("app_id")).toString();
		entry.persistMode = static_cast<std::uint32_t>(
			obj.value(QStringLiteral("persist_mode")).toInt(2));
		entry.devices = static_cast<std::uint32_t>(
			obj.value(QStringLiteral("devices")).toInt(0));
		entry.hasScreenCast =
			obj.value(QStringLiteral("has_screencast")).toBool(false);
		entry.sourceKind = obj.value(QStringLiteral("source_kind")).toString();
		entry.sourceTarget =
			obj.value(QStringLiteral("source_target")).toString();
		entry.cursorMode = static_cast<std::uint32_t>(
			obj.value(QStringLiteral("cursor_mode")).toInt(0));
		entry.createdAt = QDateTime::fromString(
			obj.value(QStringLiteral("created_at")).toString(), Qt::ISODate);
		entries_.insert(entry.token, entry);
	}
	return true;
}

bool RestoreTokenStore::save() const {
	if (filePath_.isEmpty()) {
		return false;
	}
	const QFileInfo info{filePath_};
	QDir{}.mkpath(info.absolutePath());
	QJsonArray array;
	for (const RestoreTokenEntry& entry : entries_) {
		if (entry.persistMode != 2U) {
			continue;
		}
		QJsonObject obj;
		obj.insert(QStringLiteral("token"), entry.token);
		obj.insert(QStringLiteral("app_id"), entry.appId);
		obj.insert(QStringLiteral("persist_mode"),
			static_cast<int>(entry.persistMode));
		obj.insert(
			QStringLiteral("devices"), static_cast<int>(entry.devices));
		obj.insert(QStringLiteral("has_screencast"), entry.hasScreenCast);
		obj.insert(QStringLiteral("source_kind"), entry.sourceKind);
		obj.insert(QStringLiteral("source_target"), entry.sourceTarget);
		obj.insert(
			QStringLiteral("cursor_mode"), static_cast<int>(entry.cursorMode));
		obj.insert(QStringLiteral("created_at"),
			entry.createdAt.toUTC().toString(Qt::ISODate));
		array.append(obj);
	}
	QJsonObject root;
	root.insert(QStringLiteral("version"), 1);
	root.insert(QStringLiteral("tokens"), array);
	QSaveFile file{filePath_};
	if (!file.open(QIODevice::WriteOnly)) {
		return false;
	}
	file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
	file.write(QJsonDocument{root}.toJson(QJsonDocument::Indented));
	return file.commit();
}

QString RestoreTokenStore::issueToken(const RestoreTokenEntry& entry) {
	if (entry.persistMode == 0U) {
		return {};
	}
	RestoreTokenEntry stored = entry;
	stored.token = QUuid::createUuid().toString(QUuid::WithoutBraces);
	if (!stored.createdAt.isValid()) {
		stored.createdAt = QDateTime::currentDateTimeUtc();
	}
	entries_.insert(stored.token, stored);
	if (stored.persistMode == 2U) {
		save();
	}
	return stored.token;
}

std::optional<RestoreTokenEntry> RestoreTokenStore::lookup(
	const QString& token, const QString& appId) const {
	if (token.isEmpty()) {
		return std::nullopt;
	}
	const auto it = entries_.find(token);
	if (it == entries_.end()) {
		return std::nullopt;
	}
	if (!it->appId.isEmpty() && !appId.isEmpty() && it->appId != appId) {
		return std::nullopt;
	}
	return *it;
}

bool RestoreTokenStore::revoke(const QString& token) {
	const auto it = entries_.find(token);
	if (it == entries_.end()) {
		return false;
	}
	const bool persisted = it->persistMode == 2U;
	entries_.erase(it);
	if (persisted) {
		save();
	}
	return true;
}

QList<RestoreTokenEntry> RestoreTokenStore::listEntries() const {
	return entries_.values();
}

} // namespace pane::portal
