// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/RotationOffset.hpp"

#include <QtTest>

using pane::daemon::RotationOffset;

class RotationOffsetTest : public QObject {
	Q_OBJECT

private slots:
	void validity();
	void allCombinations();
};

void RotationOffsetTest::validity() {
	QVERIFY(RotationOffset::isValid(0));
	QVERIFY(RotationOffset::isValid(90));
	QVERIFY(RotationOffset::isValid(180));
	QVERIFY(RotationOffset::isValid(270));
	QVERIFY(!RotationOffset::isValid(-90));
	QVERIFY(!RotationOffset::isValid(45));
	QVERIFY(!RotationOffset::isValid(360));
	QVERIFY(!RotationOffset::isValid(1));
}

void RotationOffsetTest::allCombinations() {
	// (sensor + offset/90) % 4 for every sensor and every offset.
	for (unsigned sensor = 0; sensor < 4; ++sensor) {
		for (int step = 0; step < 4; ++step) {
			QCOMPARE(RotationOffset::apply(sensor, step * 90),
				(sensor + static_cast<unsigned>(step)) % 4U);
		}
	}
	// The motivating case: the sensor reads 90 degrees but the panel is
	// upright at transform 0, so +270 corrects it.
	QCOMPARE(RotationOffset::apply(1, 270), 0U);
}

QTEST_MAIN(RotationOffsetTest)

#include "RotationOffsetTest.moc"
