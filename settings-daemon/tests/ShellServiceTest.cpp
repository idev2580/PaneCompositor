// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/ShellService.hpp"

#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::SettingsStore;
using pane::daemon::ShellService;

// Exercises the shell policy endpoint directly (no D-Bus needed): valid
// values are stored, invalid ones are rejected without changes.
class ShellServiceTest : public QObject {
	Q_OBJECT

private slots:
	void defaults();
	void roundTrip();
	void rejectsInvalid();
};

void ShellServiceTest::defaults() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	QVERIFY(store.load());
	ShellService service{&store};
	QCOMPARE(service.GetPanelTransparency().value("launcher").toInt(), 12);
	QCOMPARE(service.GetPanelTransparency().value("controls").toInt(), 12);
	QCOMPARE(service.GetBarPosition(), QStringLiteral("top"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("primary"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
	QCOMPARE(service.GetWallpaperType(), QStringLiteral("color"));
	QCOMPARE(service.GetWallpaperPath(), QString{});
	QCOMPARE(service.GetWallpaperColor(), QStringLiteral("#17122b"));
	QCOMPARE(service.GetWallpaperFit(), QStringLiteral("cover"));
}

void ShellServiceTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	ShellService service{&store};
	QVERIFY(service.SetPanelTransparency("launcher", 0));
	QVERIFY(service.SetPanelTransparency("controls", 100));
	QVERIFY(!service.SetPanelTransparency("controls", 101));
	QVERIFY(!service.SetPanelTransparency("launcher", -1));
	QVERIFY(!service.SetPanelTransparency("other", 50));
	QVERIFY(service.SetBarPosition(QStringLiteral("bottom")));
	QVERIFY(service.SetBarMonitors(QStringLiteral("all")));
	QSignalSpy schemeChanged{&service, &ShellService::ColorSchemeChanged};
	QVERIFY(service.SetColorScheme(QStringLiteral("light")));
	QCOMPARE(schemeChanged.count(), 1);
	QSignalSpy colorChanged{&service, &ShellService::MainColorChanged};
	QVERIFY(service.SetMainColor(QStringLiteral("blue")));
	QCOMPARE(colorChanged.count(), 1);
	QCOMPARE(service.GetMainColor(), QStringLiteral("blue"));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("bottom"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("all"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("light"));
	// Setting the stored value again is accepted without a change signal.
	QVERIFY(service.SetColorScheme(QStringLiteral("light")));
	QCOMPARE(schemeChanged.count(), 1);
	QVERIFY(service.SetMainColor(QStringLiteral("blue")));
	QCOMPARE(colorChanged.count(), 1);
	QSignalSpy wallpaperChanged{&service, &ShellService::WallpaperChanged};
	QVERIFY(service.SetWallpaperType(QStringLiteral("image")));
	QVERIFY(service.SetWallpaperPath(QStringLiteral("/tmp/wallpaper.png")));
	QVERIFY(service.SetWallpaperColor(QStringLiteral("#1122AA")));
	QVERIFY(service.SetWallpaperFit(QStringLiteral("contain")));
	QCOMPARE(wallpaperChanged.count(), 4);
	// Same values again emit nothing.
	QVERIFY(service.SetWallpaperType(QStringLiteral("image")));
	QVERIFY(service.SetWallpaperPath(QStringLiteral("/tmp/wallpaper.png")));
	QVERIFY(service.SetWallpaperColor(QStringLiteral("#1122aa")));
	QVERIFY(service.SetWallpaperFit(QStringLiteral("contain")));
	QCOMPARE(wallpaperChanged.count(), 4);

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_position"))
				 .toString(),
		QStringLiteral("bottom"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_monitors"))
				 .toString(),
		QStringLiteral("all"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("color_scheme"))
				 .toString(),
		QStringLiteral("light"));
	ShellService reloadedService{&reloaded};
	QCOMPARE(reloadedService.GetPanelTransparency().value("launcher").toInt(), 0);
	QCOMPARE(reloadedService.GetPanelTransparency().value("controls").toInt(), 100);
	QCOMPARE(reloadedService.GetColorScheme(), QStringLiteral("light"));
	QCOMPARE(reloadedService.GetMainColor(), QStringLiteral("blue"));
	QCOMPARE(reloadedService.GetWallpaperType(), QStringLiteral("image"));
	QCOMPARE(reloadedService.GetWallpaperPath(),
		QStringLiteral("/tmp/wallpaper.png"));
	QCOMPARE(reloadedService.GetWallpaperColor(), QStringLiteral("#1122aa"));
	QCOMPARE(reloadedService.GetWallpaperFit(), QStringLiteral("contain"));
}

void ShellServiceTest::rejectsInvalid() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	ShellService service{&store};
	QVERIFY(!service.SetBarPosition(QStringLiteral("sideways")));
	QVERIFY(!service.SetBarMonitors(QStringLiteral("secondary")));
	QVERIFY(!service.SetColorScheme(QStringLiteral("purple")));
	QVERIFY(!service.SetMainColor(QStringLiteral("dark")));
	QVERIFY(!service.SetWallpaperType(QStringLiteral("video")));
	QVERIFY(!service.SetWallpaperColor(QStringLiteral("red")));
	QVERIFY(!service.SetWallpaperColor(QStringLiteral("#12345")));
	QVERIFY(!service.SetWallpaperColor(QStringLiteral("#12345g")));
	QVERIFY(!service.SetWallpaperFit(QStringLiteral("zoom")));
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("top"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("primary"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	QCOMPARE(service.GetWallpaperType(), QStringLiteral("color"));
	QCOMPARE(service.GetWallpaperColor(), QStringLiteral("#17122b"));
	QCOMPARE(service.GetWallpaperFit(), QStringLiteral("cover"));
	QVERIFY(store.shellConfig().isEmpty());
	// A hand-edited unknown value reads as the default.
	store.updateShellConfig(
		QVariantMap{{QStringLiteral("color_scheme"), QStringLiteral("neon")}});
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	store.updateShellConfig(
		QVariantMap{{QStringLiteral("main_color"), QStringLiteral("green")}});
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
	store.updateShellConfig(QVariantMap{
		{QStringLiteral("wallpaper_type"), QStringLiteral("gradient")},
		{QStringLiteral("wallpaper_color"), QStringLiteral("invalid")},
		{QStringLiteral("wallpaper_fit"), QStringLiteral("bogus")},
	});
	QCOMPARE(service.GetWallpaperType(), QStringLiteral("color"));
	QCOMPARE(service.GetWallpaperColor(), QStringLiteral("#17122b"));
	QCOMPARE(service.GetWallpaperFit(), QStringLiteral("cover"));
	// Setting the default over an unknown stored value replaces it and
	// announces the change, although the value read back was already the
	// default.
	QSignalSpy schemeChanged{&service, &ShellService::ColorSchemeChanged};
	QVERIFY(service.SetColorScheme(QStringLiteral("dark")));
	QCOMPARE(schemeChanged.count(), 1);
	QCOMPARE(store.shellConfig().value(QStringLiteral("color_scheme")).toString(),
		QStringLiteral("dark"));
	QSignalSpy colorChanged{&service, &ShellService::MainColorChanged};
	QVERIFY(service.SetMainColor(QStringLiteral("purple")));
	QCOMPARE(colorChanged.count(), 1);
	QCOMPARE(store.shellConfig().value(QStringLiteral("main_color")).toString(),
		QStringLiteral("purple"));
}

QTEST_MAIN(ShellServiceTest)

#include "ShellServiceTest.moc"
