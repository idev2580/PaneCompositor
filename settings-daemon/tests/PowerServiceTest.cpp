// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PowerService.hpp"
#include "pane/daemon/SettingsStore.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::PowerService;
using pane::daemon::SettingsStore;

// Exercises the power policy endpoint without a compositor (null client):
// valid actions are stored, invalid ones are rejected without changes.
class PowerServiceTest : public QObject {
	Q_OBJECT

private slots:
	void defaults();
	void roundTrip();
	void rejectsInvalid();
	void ignoresUnknownStoredValue();
	void screenOffTimeout();
	void autoSuspendTimeout();
	void showBatteryPercentage();
};

void PowerServiceTest::autoSuspendTimeout() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	PowerService service{nullptr, &store};
	QCOMPARE(service.GetAutoSuspendTimeout(), 0U);
	QSignalSpy spy{&service, &PowerService::AutoSuspendTimeoutChanged};
	QVERIFY(service.SetAutoSuspendTimeout(600));
	QCOMPARE(spy.count(), 1);
	QVERIFY(!service.SetAutoSuspendTimeout(24U * 60U * 60U + 1U));
	QCOMPARE(service.GetAutoSuspendTimeout(), 600U);
	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	PowerService again{nullptr, &reloaded};
	QCOMPARE(again.GetAutoSuspendTimeout(), 600U);
}

void PowerServiceTest::showBatteryPercentage() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	PowerService service{nullptr, &store};
	QCOMPARE(service.GetShowBatteryPercentage(), true);
	QSignalSpy spy{&service, &PowerService::ShowBatteryPercentageChanged};
	QVERIFY(service.SetShowBatteryPercentage(false));
	QCOMPARE(spy.count(), 1);
	QCOMPARE(service.GetShowBatteryPercentage(), false);
	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	PowerService again{nullptr, &reloaded};
	QCOMPARE(again.GetShowBatteryPercentage(), false);
}

void PowerServiceTest::screenOffTimeout() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	PowerService service{nullptr, &store};
	QCOMPARE(service.GetScreenOffTimeout(), 0U);
	QSignalSpy spy{&service, &PowerService::ScreenOffTimeoutChanged};
	QVERIFY(service.SetScreenOffTimeout(300));
	QCOMPARE(spy.count(), 1);
	QVERIFY(!service.SetScreenOffTimeout(24U * 60U * 60U + 1U));
	QCOMPARE(service.GetScreenOffTimeout(), 300U);
	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	PowerService again{nullptr, &reloaded};
	QCOMPARE(again.GetScreenOffTimeout(), 300U);
}

void PowerServiceTest::defaults() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	QVERIFY(store.load());
	PowerService service{nullptr, &store};
	QCOMPARE(service.GetPowerButtonAction(), QStringLiteral("system"));
	QCOMPARE(service.GetLidCloseAction(), QStringLiteral("system"));
}

void PowerServiceTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	PowerService service{nullptr, &store};
	QSignalSpy buttonSpy{&service, &PowerService::PowerButtonActionChanged};
	QSignalSpy lidSpy{&service, &PowerService::LidCloseActionChanged};
	QVERIFY(service.SetPowerButtonAction(QStringLiteral("screen_off")));
	QVERIFY(service.SetLidCloseAction(QStringLiteral("ignore")));
	QCOMPARE(buttonSpy.count(), 1);
	QCOMPARE(lidSpy.count(), 1);
	QCOMPARE(service.GetPowerButtonAction(), QStringLiteral("screen_off"));
	QCOMPARE(service.GetLidCloseAction(), QStringLiteral("ignore"));

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	PowerService again{nullptr, &reloaded};
	QCOMPARE(again.GetPowerButtonAction(), QStringLiteral("screen_off"));
	QCOMPARE(again.GetLidCloseAction(), QStringLiteral("ignore"));
}

void PowerServiceTest::rejectsInvalid() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	PowerService service{nullptr, &store};
	// The power button does not offer "ignore"; "suspend" is not offered yet.
	QVERIFY(!service.SetPowerButtonAction(QStringLiteral("ignore")));
	QVERIFY(!service.SetPowerButtonAction(QStringLiteral("suspend")));
	QVERIFY(!service.SetLidCloseAction(QStringLiteral("suspend")));
	QVERIFY(!service.SetLidCloseAction(QString{}));
	QVERIFY(store.powerConfig().isEmpty());
}

void PowerServiceTest::ignoresUnknownStoredValue() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	QFile file{path};
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(R"({"version": 2, "power": {"power_button": "ignore", "lid_close": 3}})");
	file.close();
	SettingsStore store{path};
	QVERIFY(store.load());
	PowerService service{nullptr, &store};
	QCOMPARE(service.GetPowerButtonAction(), QStringLiteral("system"));
	QCOMPARE(service.GetLidCloseAction(), QStringLiteral("system"));
}

QTEST_MAIN(PowerServiceTest)

#include "PowerServiceTest.moc"
