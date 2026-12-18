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

QString passwordField(const QString& settingName) {
	return settingName == QStringLiteral("802-1x") ? QStringLiteral("password")
												   : QStringLiteral("psk");
}

} // namespace pane::daemon::WifiStoredSecrets
