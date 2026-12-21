// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PortalSettingsService.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/ShellService.hpp"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::PortalAccentColor;
using pane::daemon::PortalSettingsMap;
using pane::daemon::PortalSettingsService;
using pane::daemon::SettingsStore;
using pane::daemon::ShellService;

class PortalSettingsServiceTest : public QObject {
	Q_OBJECT

private slots:
	void readAllAndGlobbing();
	void readSingleAndSignals();
};

void PortalSettingsServiceTest::readAllAndGlobbing() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	ShellService shell{&store};
	PortalSettingsService portal{&shell};

	QCOMPARE(portal.version(), 1U);
	const PortalSettingsMap all = portal.ReadAll({});
	QVERIFY(all.contains(QStringLiteral("org.freedesktop.appearance")));
	const QVariantMap appearance =
		all.value(QStringLiteral("org.freedesktop.appearance"));
	QCOMPARE(appearance.value(QStringLiteral("color-scheme")).toUInt(), 1U);
	const auto accent =
		appearance.value(QStringLiteral("accent-color")).value<PortalAccentColor>();
	QVERIFY(accent.r > 0.45 && accent.b > 0.90);

	const PortalSettingsMap glob =
		portal.ReadAll({QStringLiteral("org.freedesktop.*")});
	QVERIFY(glob.contains(QStringLiteral("org.freedesktop.appearance")));

	const PortalSettingsMap none =
		portal.ReadAll({QStringLiteral("org.example.other")});
	QVERIFY(none.isEmpty());
}

void PortalSettingsServiceTest::readSingleAndSignals() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	ShellService shell{&store};
	PortalSettingsService portal{&shell};

	QCOMPARE(portal.Read(QStringLiteral("org.freedesktop.appearance"),
					   QStringLiteral("color-scheme"))
				 .variant()
				 .toUInt(),
		1U);

	QSignalSpy spy{&portal, &PortalSettingsService::SettingChanged};
	QVERIFY(shell.SetColorScheme(QStringLiteral("light")));
	QCOMPARE(spy.count(), 1);
	QCOMPARE(spy.at(0).at(0).toString(),
		QStringLiteral("org.freedesktop.appearance"));
	QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("color-scheme"));
	QCOMPARE(spy.at(0).at(2).value<QDBusVariant>().variant().toUInt(), 2U);

	QVERIFY(shell.SetMainColor(QStringLiteral("blue")));
	QCOMPARE(spy.count(), 2);
	QCOMPARE(spy.at(1).at(1).toString(), QStringLiteral("accent-color"));
	const auto blue = spy.at(1)
						  .at(2)
						  .value<QDBusVariant>()
						  .variant()
						  .value<PortalAccentColor>();
	QVERIFY(blue.r < 0.20 && blue.b > 0.90);
}

QTEST_MAIN(PortalSettingsServiceTest)

#include "PortalSettingsServiceTest.moc"
