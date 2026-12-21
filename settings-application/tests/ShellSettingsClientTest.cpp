// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/ShellSettingsClient.hpp"

#include <QtTest>

using pane::settings::ShellSettingsClient;

// Without a settings daemon on the session bus the client must stay
// unusable-but-harmless: unavailable, default values, failed applies.
class ShellSettingsClientTest : public QObject {
	Q_OBJECT

private slots:
	void missingDaemon();
};

void ShellSettingsClientTest::missingDaemon() {
	ShellSettingsClient client;
	QVERIFY(!client.available());
	QCOMPARE(client.barPosition(), QStringLiteral("top"));
	QCOMPARE(client.barMonitors(), QStringLiteral("primary"));
	QCOMPARE(client.colorScheme(), QStringLiteral("dark"));
	QCOMPARE(client.mainColor(), QStringLiteral("purple"));
	QCOMPARE(client.wallpaperType(), QStringLiteral("color"));
	QCOMPARE(client.wallpaperPath(), QString{});
	QCOMPARE(client.wallpaperSource(), QUrl{});
	QCOMPARE(client.wallpaperColor(), QStringLiteral("#17122b"));
	QCOMPARE(client.wallpaperFit(), QStringLiteral("cover"));
	QVERIFY(!client.setBarPosition(QStringLiteral("bottom")));
	QVERIFY(!client.setBarMonitors(QStringLiteral("all")));
	QVERIFY(!client.setColorScheme(QStringLiteral("light")));
	QVERIFY(!client.setMainColor(QStringLiteral("blue")));
	QVERIFY(!client.setWallpaperType(QStringLiteral("image")));
	QVERIFY(!client.setWallpaperPath(QStringLiteral("/tmp/wall.png")));
	QVERIFY(!client.setWallpaperUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/wall.png"))));
	QVERIFY(!client.setWallpaperColor(QStringLiteral("#223344")));
	QVERIFY(!client.setWallpaperFit(QStringLiteral("contain")));
	client.refresh();
	QVERIFY(!client.available());
	// Failed applies keep the last known values for display.
	QCOMPARE(client.barPosition(), QStringLiteral("top"));
	QCOMPARE(client.barMonitors(), QStringLiteral("primary"));
	QCOMPARE(client.colorScheme(), QStringLiteral("dark"));
	QCOMPARE(client.mainColor(), QStringLiteral("purple"));
	QCOMPARE(client.wallpaperType(), QStringLiteral("color"));
	QCOMPARE(client.wallpaperPath(), QString{});
	QCOMPARE(client.wallpaperColor(), QStringLiteral("#17122b"));
	QCOMPARE(client.wallpaperFit(), QStringLiteral("cover"));
}

QTEST_MAIN(ShellSettingsClientTest)

#include "ShellSettingsClientTest.moc"
