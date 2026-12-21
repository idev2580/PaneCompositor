// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/PowerSettingsClient.hpp"

#include <QtTest>

using pane::settings::PowerSettingsClient;

// Without a settings daemon on the session bus the client must stay
// unusable-but-harmless: unavailable, default values, failed applies.
class PowerSettingsClientTest : public QObject {
	Q_OBJECT

private slots:
	void missingDaemon();
};

void PowerSettingsClientTest::missingDaemon() {
	PowerSettingsClient client;
	QVERIFY(!client.available());
	QCOMPARE(client.powerButtonAction(), QStringLiteral("system"));
	QCOMPARE(client.lidCloseAction(), QStringLiteral("system"));
	QVERIFY(!client.setPowerButtonAction(QStringLiteral("screen_off")));
	QVERIFY(!client.setLidCloseAction(QStringLiteral("ignore")));
	QVERIFY(!client.setScreenOffTimeout(300));
	QCOMPARE(client.screenOffTimeout(), 0U);
	QVERIFY(!client.setAutoSuspendTimeout(600));
	QCOMPARE(client.autoSuspendTimeout(), 0U);
	QCOMPARE(client.showBatteryPercentage(), true);
	QVERIFY(!client.setShowBatteryPercentage(false));
	QCOMPARE(client.showBatteryPercentage(), true);
	client.refresh();
	QVERIFY(!client.available());
	QCOMPARE(client.powerButtonAction(), QStringLiteral("system"));
	QCOMPARE(client.lidCloseAction(), QStringLiteral("system"));
}

QTEST_MAIN(PowerSettingsClientTest)

#include "PowerSettingsClientTest.moc"
