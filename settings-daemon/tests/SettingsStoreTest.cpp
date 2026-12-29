// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SettingsStore.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::SettingsStore;

class SettingsStoreTest : public QObject {
	Q_OBJECT

private slots:
	void roundTrip();
	void partialMerge();
	void missingFileLoadsEmpty();
	void autoRotateMonitors();
	void positionsAreNotStored();
	void positionsOnlyPatchStoresNothing();
	void touchAssignmentRoundTrip();
	void inputConfigRoundTrip();
	void inputConfigAbsentByDefault();
	void xwaylandConfigRoundTrip();
	void xwaylandConfigAbsentByDefault();
	void shellConfigRoundTrip();
	void shellConfigAbsentByDefault();
	void shortcutOverridesRoundTrip();
	void clearMonitorKey();
	void legacyVersionLoadsAsLegacy();
	void legacyMigrationDropsPosition();
};

namespace {

const QString testId{QStringLiteral("mon:HDMI-A-1|ACME X24|12345")};

void writeJson(const QString& path, const QJsonObject& root) {
	QFile file{path};
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
	file.write(QJsonDocument{root}.toJson());
}

} // namespace

void SettingsStoreTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.setPrimary(testId);
	QVariantMap config{
		{QStringLiteral("width"), 2560},
		{QStringLiteral("height"), 1440},
		{QStringLiteral("refresh"), 60000},
		{QStringLiteral("scale"), 1.5},
		{QStringLiteral("transform"), 1u},
		{QStringLiteral("enabled"), true},
		{QStringLiteral("auto_rotate"), false},
		{QStringLiteral("rotation_offset"), 270},
	};
	store.updateMonitorConfig(testId, config);
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.primary(), testId);
	const QVariantMap back = reloaded.monitorConfig(testId);
	QCOMPARE(back.value(QStringLiteral("width")).toInt(), 2560);
	QCOMPARE(back.value(QStringLiteral("height")).toInt(), 1440);
	QCOMPARE(back.value(QStringLiteral("refresh")).toInt(), 60000);
	QCOMPARE(back.value(QStringLiteral("scale")).toDouble(), 1.5);
	QCOMPARE(back.value(QStringLiteral("transform")).toUInt(), 1u);
	QCOMPARE(back.value(QStringLiteral("enabled")).toBool(), true);
	QCOMPARE(back.value(QStringLiteral("auto_rotate")).toBool(), false);
	QCOMPARE(back.value(QStringLiteral("rotation_offset")).toInt(), 270);
	QCOMPARE(reloaded.configuredMonitors(), QStringList{testId});
	QVERIFY(!reloaded.hasLegacyOutputs());
}

void SettingsStoreTest::partialMerge() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("width"), 1920},
			{QStringLiteral("height"), 1080}});
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("scale"), 2.0}});
	const QVariantMap merged = store.monitorConfig(testId);
	QCOMPARE(merged.value(QStringLiteral("width")).toInt(), 1920);
	QCOMPARE(merged.value(QStringLiteral("height")).toInt(), 1080);
	QCOMPARE(merged.value(QStringLiteral("scale")).toDouble(), 2.0);
	QVERIFY(!merged.contains(QStringLiteral("transform")));
}

void SettingsStoreTest::missingFileLoadsEmpty() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("does-not-exist.json"))};
	QVERIFY(store.load());
	QVERIFY(store.primary().isEmpty());
	QVERIFY(store.configuredMonitors().isEmpty());
	QVERIFY(!store.hasLegacyOutputs());
}

void SettingsStoreTest::autoRotateMonitors() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateMonitorConfig(QStringLiteral("mon:eDP-1|||"),
		QVariantMap{{QStringLiteral("auto_rotate"), true}});
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("auto_rotate"), false}});
	QCOMPARE(store.autoRotateMonitors(),
		QStringList{QStringLiteral("mon:eDP-1|||")});
}

void SettingsStoreTest::positionsAreNotStored() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("x"), 1920}, {QStringLiteral("y"), 0},
			{QStringLiteral("scale"), 1.5}});
	const QVariantMap merged = store.monitorConfig(testId);
	QVERIFY(!merged.contains(QStringLiteral("x")));
	QVERIFY(!merged.contains(QStringLiteral("y")));
	QCOMPARE(merged.value(QStringLiteral("scale")).toDouble(), 1.5);
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	const QVariantMap back = reloaded.monitorConfig(testId);
	QVERIFY(!back.contains(QStringLiteral("x")));
	QVERIFY(!back.contains(QStringLiteral("y")));
}

void SettingsStoreTest::positionsOnlyPatchStoresNothing() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("x"), 100}, {QStringLiteral("y"), 200}});
	QVERIFY(store.monitorConfig(testId).isEmpty());
	QVERIFY(store.configuredMonitors().isEmpty());
	// A positions-only patch must not wipe existing keys either.
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("scale"), 1.5}});
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("x"), 100}, {QStringLiteral("y"), 200}});
	QCOMPARE(store.monitorConfig(testId).value(QStringLiteral("scale")).toDouble(),
		1.5);
}

void SettingsStoreTest::touchAssignmentRoundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("touch"),
			QStringList{QStringLiteral("touch:ELAN|04f3:2a5c|s1|p1")}}});
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.monitorConfig(testId)
				 .value(QStringLiteral("touch"))
				 .toStringList(),
		QStringList{QStringLiteral("touch:ELAN|04f3:2a5c|s1|p1")});
}

void SettingsStoreTest::inputConfigRoundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.updateInputConfig(QVariantMap{
		{QStringLiteral("tap_to_click"), false},
		{QStringLiteral("touchpad_natural_scroll"), true},
		{QStringLiteral("mouse_natural_scroll"), false},
		{QStringLiteral("virtual_keyboard"),
			QStringLiteral("/usr/share/applications/org.fcitx.Fcitx5.desktop")},
		{QStringLiteral("osk_mode"), QStringLiteral("pinned")},
		{QStringLiteral("key_remaps"),
			QVariantMap{
				{QStringLiteral("RALT"), QStringLiteral("Hangul")},
				{QStringLiteral("CAPS"), QStringLiteral("Escape")},
			}},
	});
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.inputConfig().value(QStringLiteral("touchpad_natural_scroll")), QVariant{true});
	QCOMPARE(reloaded.inputConfig().value(QStringLiteral("mouse_natural_scroll")), QVariant{false});
	QCOMPARE(reloaded.inputConfig()
				 .value(QStringLiteral("tap_to_click"), true)
				 .toBool(),
		false);
	QCOMPARE(reloaded.inputConfig()
				 .value(QStringLiteral("virtual_keyboard"))
				 .toString(),
		QStringLiteral("/usr/share/applications/org.fcitx.Fcitx5.desktop"));
	QCOMPARE(reloaded.inputConfig()
				 .value(QStringLiteral("osk_mode"))
				 .toString(),
		QStringLiteral("pinned"));
	const QVariantMap remaps = reloaded.inputConfig()
								   .value(QStringLiteral("key_remaps"))
								   .toMap();
	QCOMPARE(remaps.value(QStringLiteral("RALT")).toString(),
		QStringLiteral("Hangul"));
	QCOMPARE(remaps.value(QStringLiteral("CAPS")).toString(),
		QStringLiteral("Escape"));
}

void SettingsStoreTest::inputConfigAbsentByDefault() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("does-not-exist.json"))};
	QVERIFY(store.load());
	QVERIFY(store.inputConfig().isEmpty());
}

void SettingsStoreTest::xwaylandConfigRoundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.updateXwaylandConfig(
		QVariantMap{{QStringLiteral("scale_apps"), true}});
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.xwaylandConfig()
				 .value(QStringLiteral("scale_apps"), false)
				 .toBool(),
		true);
}

void SettingsStoreTest::xwaylandConfigAbsentByDefault() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("does-not-exist.json"))};
	QVERIFY(store.load());
	QVERIFY(store.xwaylandConfig().isEmpty());
}

void SettingsStoreTest::shellConfigRoundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.updateShellConfig(QVariantMap{
		{QStringLiteral("bar_position"), QStringLiteral("bottom")},
		{QStringLiteral("bar_monitors"), QStringLiteral("all")},
		{QStringLiteral("wallpaper_type"), QStringLiteral("image")},
		{QStringLiteral("wallpaper_path"), QStringLiteral("/tmp/wall.png")},
		{QStringLiteral("wallpaper_color"), QStringLiteral("#223344")},
		{QStringLiteral("wallpaper_fit"), QStringLiteral("contain")},
	});
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_position"), QStringLiteral("top"))
				 .toString(),
		QStringLiteral("bottom"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_monitors"),
					 QStringLiteral("primary"))
				 .toString(),
		QStringLiteral("all"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("wallpaper_type"))
				 .toString(),
		QStringLiteral("image"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("wallpaper_path"))
				 .toString(),
		QStringLiteral("/tmp/wall.png"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("wallpaper_color"))
				 .toString(),
		QStringLiteral("#223344"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("wallpaper_fit"))
				 .toString(),
		QStringLiteral("contain"));
}

void SettingsStoreTest::shellConfigAbsentByDefault() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("does-not-exist.json"))};
	QVERIFY(store.load());
	QVERIFY(store.shellConfig().isEmpty());
}

void SettingsStoreTest::shortcutOverridesRoundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	QVERIFY(store.shortcutOverrides().isEmpty());
	const QMap<QString, QStringList> overrides{
		{QStringLiteral("session.quit"),
			{QStringLiteral("Alt+F1"), QStringLiteral("Ctrl+Alt+Delete")}},
		// An empty list means "no keys" and must survive the round trip.
		{QStringLiteral("window.focus_next"), {}},
	};
	store.setShortcutOverrides(overrides);
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.shortcutOverrides(), overrides);
}

void SettingsStoreTest::clearMonitorKey() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateMonitorConfig(testId,
		QVariantMap{{QStringLiteral("touch"),
				QStringList{QStringLiteral("touch:ELAN|04f3:2a5c|s1|p1")}},
			{QStringLiteral("scale"), 1.5}});
	store.clearMonitorKey(testId, QStringLiteral("touch"));
	const QVariantMap kept = store.monitorConfig(testId);
	QVERIFY(!kept.contains(QStringLiteral("touch")));
	QCOMPARE(kept.value(QStringLiteral("scale")).toDouble(), 1.5);
	store.clearMonitorKey(testId, QStringLiteral("scale"));
	QVERIFY(store.monitorConfig(testId).isEmpty());
	QVERIFY(store.configuredMonitors().isEmpty());
}

void SettingsStoreTest::legacyVersionLoadsAsLegacy() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	writeJson(path,
		QJsonObject{
			{QStringLiteral("version"), 1},
			{QStringLiteral("primary"), QStringLiteral("HDMI-A-1")},
			{QStringLiteral("outputs"),
				QJsonObject{
					{QStringLiteral("HDMI-A-1"),
						QJsonObject{
							{QStringLiteral("scale"), 1.5},
							{QStringLiteral("x"), 1920},
							{QStringLiteral("y"), 0},
						}},
				}},
		});
	SettingsStore store{path};
	QVERIFY(store.load());
	// A version-1 primary is a connector name until migration converts it.
	QCOMPARE(store.primary(), QStringLiteral("HDMI-A-1"));
	QVERIFY(store.configuredMonitors().isEmpty());
	QVERIFY(store.hasLegacyOutputs());
	const QVariantMap legacy = store.legacyOutputConfig(QStringLiteral("HDMI-A-1"));
	QCOMPARE(legacy.value(QStringLiteral("scale")).toDouble(), 1.5);
	// Nothing is lost before migration: the leftover is written back.
	QVERIFY(store.save());
	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QVERIFY(reloaded.hasLegacyOutputs());
}

void SettingsStoreTest::legacyMigrationDropsPosition() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	writeJson(path,
		QJsonObject{
			{QStringLiteral("version"), 1},
			{QStringLiteral("primary"), QStringLiteral("HDMI-A-1")},
			{QStringLiteral("outputs"),
				QJsonObject{
					{QStringLiteral("HDMI-A-1"),
						QJsonObject{
							{QStringLiteral("scale"), 1.5},
							{QStringLiteral("x"), 1920},
							{QStringLiteral("y"), 0},
							{QStringLiteral("auto_rotate"), true},
						}},
				}},
		});
	SettingsStore store{path};
	QVERIFY(store.load());
	// Same steps Daemon::applyStoredConfigs performs on connect.
	store.updateMonitorConfig(testId,
		store.legacyOutputConfig(QStringLiteral("HDMI-A-1")));
	store.dropLegacyOutput(QStringLiteral("HDMI-A-1"));
	store.setPrimary(testId);
	QVERIFY(!store.hasLegacyOutputs());
	const QVariantMap migrated = store.monitorConfig(testId);
	QCOMPARE(migrated.value(QStringLiteral("scale")).toDouble(), 1.5);
	QCOMPARE(migrated.value(QStringLiteral("auto_rotate")).toBool(), true);
	QVERIFY(!migrated.contains(QStringLiteral("x")));
	QVERIFY(!migrated.contains(QStringLiteral("y")));
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.primary(), testId);
	QVERIFY(!reloaded.hasLegacyOutputs());
	QCOMPARE(reloaded.autoRotateMonitors(), QStringList{testId});
}

QTEST_MAIN(SettingsStoreTest)

#include "SettingsStoreTest.moc"
