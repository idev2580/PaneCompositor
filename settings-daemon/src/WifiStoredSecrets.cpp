// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/WifiStoredSecrets.hpp"

#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Setting>

#include <QJsonDocument>
#include <QJsonObject>

namespace pane::daemon::WifiStoredSecrets {

QString service() {
	return QStringLiteral("Network Management");
}

QString key(const QString& connectionUuid, const QString& settingName) {
	return QLatin1Char('{') + connectionUuid + QStringLiteral("};") + settingName;
}

std::optional<NMVariantMapMap> complete(const NMVariantMapMap& connection,
	const QString& settingName, const QString& storedJson, bool requestNew) {
	const QJsonDocument document = QJsonDocument::fromJson(storedJson.toUtf8());
	if (!document.isObject() || document.object().isEmpty()) {
		return std::nullopt;
	}
	NetworkManager::ConnectionSettings settings{connection};
	const NetworkManager::Setting::Ptr setting = settings.setting(settingName);
	if (!setting) {
		return std::nullopt;
	}
	NMStringMap stored;
	const QVariantMap values = document.object().toVariantMap();
	for (auto it = values.cbegin(); it != values.cend(); ++it) {
		stored.insert(it.key(), it.value().toString());
	}
	setting->secretsFromStringMap(stored);
	if (!setting->needSecrets(requestNew).isEmpty()) {
		return std::nullopt;
	}
	NMVariantMapMap secrets = connection;
	secrets.insert(settingName, setting->secretsToMap());
	return secrets;
}

QString askableField(const NMVariantMapMap& connection, const QString& settingName,
	const QStringList& hints, bool requestNew) {
	static const QStringList askable{QStringLiteral("psk"), QStringLiteral("wep-key0"),
		QStringLiteral("wep-key1"), QStringLiteral("wep-key2"), QStringLiteral("wep-key3"),
		QStringLiteral("leap-password"), QStringLiteral("password")};
	for (const QString& hint : hints) {
		if (askable.contains(hint)) {
			return hint;
		}
	}
	if (!hints.isEmpty()) {
		return {}; // NetworkManager wants something else
	}
	NetworkManager::ConnectionSettings settings{connection};
	const NetworkManager::Setting::Ptr setting = settings.setting(settingName);
	if (!setting) {
		return {};
	}
	QStringList needed = setting->needSecrets(requestNew);
	// 802.1X lists "password-raw" next to "password" as an alternative form
	// of the same secret (Security8021xSetting::needSecrets).
	needed.removeAll(QStringLiteral("password-raw"));
	if (needed.size() != 1 || !askable.contains(needed.first())) {
		return {};
	}
	return needed.first();
}

QString flagsField(const QString& field) {
	if (field.startsWith(QStringLiteral("wep-key"))) {
		return QStringLiteral("wep-key-flags");
	}
	return field + QStringLiteral("-flags");
}

} // namespace pane::daemon::WifiStoredSecrets
