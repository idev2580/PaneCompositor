#include "pane/daemon/SettingsStore.hpp"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace pane::daemon {
namespace {

constexpr int settingsVersion = 1;

QVariantMap jsonToMap(const QJsonObject& object) {
	QVariantMap map;
	if (object.contains(QStringLiteral("width"))) {
		map.insert(QStringLiteral("width"), object.value(QStringLiteral("width")).toInt());
	}
	if (object.contains(QStringLiteral("height"))) {
		map.insert(QStringLiteral("height"), object.value(QStringLiteral("height")).toInt());
	}
	if (object.contains(QStringLiteral("refresh"))) {
		map.insert(QStringLiteral("refresh"), object.value(QStringLiteral("refresh")).toInt());
	}
	if (object.contains(QStringLiteral("scale"))) {
		map.insert(QStringLiteral("scale"), object.value(QStringLiteral("scale")).toDouble());
	}
	if (object.contains(QStringLiteral("transform"))) {
		map.insert(QStringLiteral("transform"),
			static_cast<unsigned>(object.value(QStringLiteral("transform")).toInt()));
	}
	if (object.contains(QStringLiteral("x"))) {
		map.insert(QStringLiteral("x"), object.value(QStringLiteral("x")).toInt());
	}
	if (object.contains(QStringLiteral("y"))) {
		map.insert(QStringLiteral("y"), object.value(QStringLiteral("y")).toInt());
	}
	if (object.contains(QStringLiteral("enabled"))) {
		map.insert(QStringLiteral("enabled"), object.value(QStringLiteral("enabled")).toBool());
	}
	if (object.contains(QStringLiteral("auto_rotate"))) {
		map.insert(QStringLiteral("auto_rotate"),
			object.value(QStringLiteral("auto_rotate")).toBool());
	}
	return map;
}

QJsonObject mapToJson(const QVariantMap& map) {
	QJsonObject object;
	for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
		object.insert(it.key(), QJsonValue::fromVariant(it.value()));
	}
	return object;
}

} // namespace

QString SettingsStore::defaultFilePath() {
	const QString configDir =
		QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
	return configDir + QStringLiteral("/pane/display-settings.json");
}

SettingsStore::SettingsStore(const QString& filePath, QObject* parent)
	: QObject{parent}, filePath_{filePath} {}

bool SettingsStore::load() {
	QFile file{filePath_};
	if (!file.exists()) {
		return true;
	}
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return false;
	}
	QJsonParseError error{};
	const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return false;
	}
	const QJsonObject root = document.object();
	primary_.clear();
	outputs_.clear();
	primary_ = root.value(QStringLiteral("primary")).toString();
	const QJsonObject outputs = root.value(QStringLiteral("outputs")).toObject();
	for (auto it = outputs.constBegin(); it != outputs.constEnd(); ++it) {
		if (it.value().isObject()) {
			outputs_.insert(it.key(), jsonToMap(it.value().toObject()));
		}
	}
	return true;
}

bool SettingsStore::save() const {
	QDir().mkpath(QFileInfo{filePath_}.absolutePath());
	QFile file{filePath_};
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
		return false;
	}
	QJsonObject outputs;
	for (auto it = outputs_.constBegin(); it != outputs_.constEnd(); ++it) {
		outputs.insert(it.key(), mapToJson(it.value()));
	}
	const QJsonObject root{
		{QStringLiteral("version"), settingsVersion},
		{QStringLiteral("primary"), primary_},
		{QStringLiteral("outputs"), outputs},
	};
	file.write(QJsonDocument{root}.toJson(QJsonDocument::Indented));
	return true;
}

void SettingsStore::setPrimary(const QString& primary) {
	primary_ = primary;
}

QVariantMap SettingsStore::outputConfig(const QString& name) const {
	return outputs_.value(name);
}

void SettingsStore::updateOutputConfig(const QString& name, const QVariantMap& patch) {
	QVariantMap merged = outputs_.value(name);
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		merged.insert(it.key(), it.value());
	}
	outputs_.insert(name, merged);
}

QStringList SettingsStore::configuredOutputs() const {
	return outputs_.keys();
}

QStringList SettingsStore::autoRotateOutputs() const {
	QStringList names;
	for (auto it = outputs_.constBegin(); it != outputs_.constEnd(); ++it) {
		if (it.value().value(QStringLiteral("auto_rotate"), false).toBool()) {
			names.append(it.key());
		}
	}
	return names;
}

} // namespace pane::daemon
