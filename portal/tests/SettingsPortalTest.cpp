// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ColorSchemeClient.hpp"
#include "pane/portal/SettingsPortal.hpp"

#include <QSignalSpy>
#include <QtTest/QtTest>

class SettingsPortalTest : public QObject {
	Q_OBJECT

private Q_SLOTS:
	void readsAppearanceAndEmitsChanges() {
		pane::portal::ColorSchemeClient colors;
		QObject host;
		pane::portal::SettingsPortal portal{&colors, &host};

		QCOMPARE(portal.version(), 1U);
		QCOMPARE(portal.colorSchemeValue(), 1U);

		const auto all =
			portal.ReadAll({QStringLiteral("org.freedesktop.appearance")});
		QVERIFY(all.contains(QStringLiteral("org.freedesktop.appearance")));
		QCOMPARE(all.value(QStringLiteral("org.freedesktop.appearance"))
					 .value(QStringLiteral("color-scheme"))
					 .toUInt(),
			1U);

		QSignalSpy spy{&portal, &pane::portal::SettingsPortal::SettingChanged};
		colors.setValuesForTest(
			QStringLiteral("light"), QStringLiteral("blue"));
		QCOMPARE(portal.colorSchemeValue(), 2U);
		QCOMPARE(spy.count(), 2);
	}
};

QTEST_MAIN(SettingsPortalTest)
#include "SettingsPortalTest.moc"
