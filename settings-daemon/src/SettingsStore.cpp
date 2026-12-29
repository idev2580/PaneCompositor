// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SettingsStore.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace pane::daemon {
namespace {

constexpr int settingsVersion = 2;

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
	if (object.contains(QStringLiteral("rotation_offset"))) {
		map.insert(QStringLiteral("rotation_offset"),
			object.value(QStringLiteral("rotation_offset")).toInt());
	}
	if (object.contains(QStringLiteral("touch"))) {
		map.insert(QStringLiteral("touch"),
			object.value(QStringLiteral("touch")).toArray().toVariantList());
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

void readSection(const QJsonObject& root, const QString& key,
	QMap<QString, QVariantMap>& target) {
	const QJsonObject section = root.value(key).toObject();
	for (auto it = section.constBegin(); it != section.constEnd(); ++it) {
		if (it.value().isObject()) {
			target.insert(it.key(), jsonToMap(it.value().toObject()));
		}
	}
}

QVariantMap inputsToMap(const QJsonObject& object) {
	QVariantMap map;
	for (const auto& key : {QStringLiteral("touchpad_natural_scroll"),
			 QStringLiteral("mouse_natural_scroll")}) {
		if (object.value(key).isBool()) map.insert(key, object.value(key).toBool());
	}
	if (object.contains(QStringLiteral("tap_to_click"))) {
		map.insert(QStringLiteral("tap_to_click"),
			object.value(QStringLiteral("tap_to_click")).toBool());
	}
	if (object.value(QStringLiteral("virtual_keyboard")).isString()) {
		map.insert(QStringLiteral("virtual_keyboard"),
			object.value(QStringLiteral("virtual_keyboard")).toString());
	}
	if (object.value(QStringLiteral("osk_mode")).isString()) {
		map.insert(QStringLiteral("osk_mode"),
			object.value(QStringLiteral("osk_mode")).toString());
	}
	if (object.value(QStringLiteral("key_remaps")).isObject()) {
		const QJsonObject remapsObj =
			object.value(QStringLiteral("key_remaps")).toObject();
		QVariantMap remaps;
		for (auto it = remapsObj.constBegin(); it != remapsObj.constEnd();
			++it) {
			if (it.value().isString() && !it.key().isEmpty() &&
				!it.value().toString().isEmpty()) {
				remaps.insert(it.key(), it.value().toString());
			}
		}
		map.insert(QStringLiteral("key_remaps"), remaps);
	}
	return map;
}

QVariantMap shellToMap(const QJsonObject& object) {
	QVariantMap map;
	for (const auto& key : {QStringLiteral("launcher_transparency"),
			 QStringLiteral("controls_transparency")}) {
		const int value = object.value(key).toInt(-1);
		if (value >= 0 && value <= 100) map.insert(key, value);
	}
	if (object.contains(QStringLiteral("bar_position"))) {
		map.insert(QStringLiteral("bar_position"),
			object.value(QStringLiteral("bar_position")).toString());
	}
	if (object.contains(QStringLiteral("bar_monitors"))) {
		map.insert(QStringLiteral("bar_monitors"),
			object.value(QStringLiteral("bar_monitors")).toString());
	}
	if (object.contains(QStringLiteral("color_scheme"))) {
		map.insert(QStringLiteral("color_scheme"),
			object.value(QStringLiteral("color_scheme")).toString());
	}
	if (object.contains(QStringLiteral("main_color"))) {
		map.insert(QStringLiteral("main_color"),
			object.value(QStringLiteral("main_color")).toString());
	}
	if (object.value(QStringLiteral("wallpaper_type")).isString()) {
		map.insert(QStringLiteral("wallpaper_type"),
			object.value(QStringLiteral("wallpaper_type")).toString());
	}
	if (object.value(QStringLiteral("wallpaper_path")).isString()) {
		map.insert(QStringLiteral("wallpaper_path"),
			object.value(QStringLiteral("wallpaper_path")).toString());
	}
	if (object.value(QStringLiteral("wallpaper_color")).isString()) {
		map.insert(QStringLiteral("wallpaper_color"),
			object.value(QStringLiteral("wallpaper_color")).toString());
	}
	if (object.value(QStringLiteral("wallpaper_fit")).isString()) {
		map.insert(QStringLiteral("wallpaper_fit"),
			object.value(QStringLiteral("wallpaper_fit")).toString());
	}
	return map;
}

QVariantMap xwaylandToMap(const QJsonObject& object) {
	QVariantMap map;
	if (object.value(QStringLiteral("scale_apps")).isBool()) {
		map.insert(QStringLiteral("scale_apps"),
			object.value(QStringLiteral("scale_apps")).toBool());
	}
	return map;
}

QVariantMap hidpiToMap(const QJsonObject& object) {
	QVariantMap map;
	if (object.value(QStringLiteral("auto_scale")).isBool()) {
		map.insert(QStringLiteral("auto_scale"),
			object.value(QStringLiteral("auto_scale")).toBool());
	}
	return map;
}

QVariantMap powerToMap(const QJsonObject& object) {
	QVariantMap map;
	for (const QString& key : {QStringLiteral("power_button"),
			 QStringLiteral("lid_close")}) {
		if (object.value(key).isString()) {
			map.insert(key, object.value(key).toString());
		}
	}
	for (const QString& key : {QStringLiteral("screen_off_timeout"),
			 QStringLiteral("auto_suspend_timeout")}) {
		const QJsonValue timeout = object.value(key);
		if (timeout.isDouble() && timeout.toDouble() >= 0 &&
			timeout.toDouble() <= 24.0 * 60.0 * 60.0) {
			map.insert(key, static_cast<uint>(timeout.toDouble()));
		}
	}
	if (object.value(QStringLiteral("show_battery_percentage")).isBool()) {
		map.insert(QStringLiteral("show_battery_percentage"),
			object.value(QStringLiteral("show_battery_percentage")).toBool());
	}
	return map;
}

QVariantMap lockToMap(const QJsonObject& object) {
	QVariantMap map;
	if (object.value(QStringLiteral("lock_after_screen_off")).isBool()) {
		map.insert(QStringLiteral("lock_after_screen_off"),
			object.value(QStringLiteral("lock_after_screen_off")).toBool());
	}
	if (object.value(QStringLiteral("lock_delay")).isDouble()) {
		const int delay = object.value(QStringLiteral("lock_delay")).toInt();
		map.insert(QStringLiteral("lock_delay"),
			static_cast<uint>(qBound(0, delay, 3600)));
	}
	return map;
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
	monitors_.clear();
	legacyOutputs_.clear();
	inputs_.clear();
	shell_.clear();
	xwayland_.clear();
	hidpi_.clear();
	power_.clear();
	lock_.clear();
	brightness_.clear();
	shortcuts_.clear();
	primary_ = root.value(QStringLiteral("primary")).toString();
	// Version-1 files only have "outputs"; version-2 files may carry both
	// ("outputs" holds leftovers not yet migrated). Both land in the
	// legacy map; migration promotes entries to "monitors" on connect.
	readSection(root, QStringLiteral("monitors"), monitors_);
	readSection(root, QStringLiteral("outputs"), legacyOutputs_);
	if (root.value(QStringLiteral("inputs")).isObject()) {
		inputs_ = inputsToMap(root.value(QStringLiteral("inputs")).toObject());
	}
	if (root.value(QStringLiteral("power")).isObject()) {
		power_ = powerToMap(root.value(QStringLiteral("power")).toObject());
	}
	if (root.value(QStringLiteral("shell")).isObject()) {
		shell_ = shellToMap(root.value(QStringLiteral("shell")).toObject());
	}
	if (root.value(QStringLiteral("xwayland")).isObject()) {
		xwayland_ =
			xwaylandToMap(root.value(QStringLiteral("xwayland")).toObject());
	}
	if (root.value(QStringLiteral("hidpi")).isObject()) {
		hidpi_ = hidpiToMap(root.value(QStringLiteral("hidpi")).toObject());
	}
	if (root.value(QStringLiteral("lock")).isObject()) {
		lock_ = lockToMap(root.value(QStringLiteral("lock")).toObject());
	}
	const QJsonObject brightness =
		root.value(QStringLiteral("brightness")).toObject();
	for (auto it = brightness.constBegin(); it != brightness.constEnd(); ++it) {
		if (it.value().isDouble()) {
			brightness_.insert(it.key(), qBound(0.0, it.value().toDouble(), 1.0));
		}
	}
	const QJsonObject shortcuts =
		root.value(QStringLiteral("shortcuts")).toObject();
	for (auto it = shortcuts.constBegin(); it != shortcuts.constEnd(); ++it) {
		if (!it.value().isArray()) {
			continue;
		}
		QStringList keys;
		for (const QJsonValue& key : it.value().toArray()) {
			if (key.isString()) {
				keys.append(key.toString());
			}
		}
		shortcuts_.insert(it.key(), keys);
	}
	return true;
}

bool SettingsStore::save() const {
	QDir().mkpath(QFileInfo{filePath_}.absolutePath());
	// QSaveFile writes a temporary file and renames it on commit(), so a
	// crash or power loss mid-write never leaves a truncated settings file
	// (brightness changed outside Pane is saved on every change, D48).
	QSaveFile file{filePath_};
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
		return false;
	}
	QJsonObject monitors;
	for (auto it = monitors_.constBegin(); it != monitors_.constEnd(); ++it) {
		monitors.insert(it.key(), mapToJson(it.value()));
	}
	QJsonObject root{
		{QStringLiteral("version"), settingsVersion},
		{QStringLiteral("primary"), primary_},
		{QStringLiteral("monitors"), monitors},
	};
	if (!legacyOutputs_.isEmpty()) {
		QJsonObject outputs;
		for (auto it = legacyOutputs_.constBegin();
			it != legacyOutputs_.constEnd(); ++it) {
			outputs.insert(it.key(), mapToJson(it.value()));
		}
		root.insert(QStringLiteral("outputs"), outputs);
	}
	if (!inputs_.isEmpty()) {
		root.insert(QStringLiteral("inputs"), mapToJson(inputs_));
	}
	if (!power_.isEmpty()) {
		root.insert(QStringLiteral("power"), mapToJson(power_));
	}
	if (!shell_.isEmpty()) {
		root.insert(QStringLiteral("shell"), mapToJson(shell_));
	}
	if (!xwayland_.isEmpty()) {
		root.insert(QStringLiteral("xwayland"), mapToJson(xwayland_));
	}
	if (!hidpi_.isEmpty()) {
		root.insert(QStringLiteral("hidpi"), mapToJson(hidpi_));
	}
	if (!lock_.isEmpty()) {
		root.insert(QStringLiteral("lock"), mapToJson(lock_));
	}
	if (!brightness_.isEmpty()) {
		QJsonObject brightness;
		for (auto it = brightness_.constBegin(); it != brightness_.constEnd();
			++it) {
			brightness.insert(it.key(), it.value());
		}
		root.insert(QStringLiteral("brightness"), brightness);
	}
	if (!shortcuts_.isEmpty()) {
		QJsonObject shortcuts;
		for (auto it = shortcuts_.constBegin(); it != shortcuts_.constEnd();
			++it) {
			shortcuts.insert(it.key(), QJsonArray::fromStringList(it.value()));
		}
		root.insert(QStringLiteral("shortcuts"), shortcuts);
	}
	file.write(QJsonDocument{root}.toJson(QJsonDocument::Indented));
	return file.commit();
}

void SettingsStore::setPrimary(const QString& primary) {
	primary_ = primary;
}

QVariantMap SettingsStore::monitorConfig(const QString& id) const {
	return monitors_.value(id);
}

void SettingsStore::updateMonitorConfig(
	const QString& id, const QVariantMap& patch) {
	QVariantMap merged = monitors_.value(id);
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		merged.insert(it.key(), it.value());
	}
	// Layout positions are live-only: applying x/y moves the output, but
	// the arrangement is not part of the per-monitor settings.
	merged.remove(QStringLiteral("x"));
	merged.remove(QStringLiteral("y"));
	if (merged.isEmpty()) {
		monitors_.remove(id);
	} else {
		monitors_.insert(id, merged);
	}
}

void SettingsStore::clearMonitorKey(const QString& id, const QString& key) {
	QVariantMap merged = monitors_.value(id);
	if (!merged.contains(key)) {
		return;
	}
	merged.remove(key);
	if (merged.isEmpty()) {
		monitors_.remove(id);
	} else {
		monitors_.insert(id, merged);
	}
}

QStringList SettingsStore::configuredMonitors() const {
	return monitors_.keys();
}

QStringList SettingsStore::autoRotateMonitors() const {
	QStringList ids;
	for (auto it = monitors_.constBegin(); it != monitors_.constEnd(); ++it) {
		if (it.value().value(QStringLiteral("auto_rotate"), false).toBool()) {
			ids.append(it.key());
		}
	}
	return ids;
}

QVariantMap SettingsStore::legacyOutputConfig(const QString& name) const {
	return legacyOutputs_.value(name);
}

void SettingsStore::dropLegacyOutput(const QString& name) {
	legacyOutputs_.remove(name);
}

void SettingsStore::updateInputConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		inputs_.insert(it.key(), it.value());
	}
}

void SettingsStore::updateShellConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		shell_.insert(it.key(), it.value());
	}
}

void SettingsStore::updateXwaylandConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		xwayland_.insert(it.key(), it.value());
	}
}

void SettingsStore::updateHiDpiConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		hidpi_.insert(it.key(), it.value());
	}
}

void SettingsStore::updatePowerConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		power_.insert(it.key(), it.value());
	}
}

void SettingsStore::updateLockConfig(const QVariantMap& patch) {
	for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
		lock_.insert(it.key(), it.value());
	}
}

std::optional<double> SettingsStore::brightness(const QString& id) const {
	const auto it = brightness_.constFind(id);
	if (it == brightness_.constEnd()) {
		return std::nullopt;
	}
	return *it;
}

void SettingsStore::setBrightness(const QString& id, double value) {
	brightness_.insert(id, qBound(0.0, value, 1.0));
}

void SettingsStore::setShortcutOverrides(
	const QMap<QString, QStringList>& overrides) {
	shortcuts_ = overrides;
}

} // namespace pane::daemon
