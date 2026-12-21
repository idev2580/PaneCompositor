// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BrightnessScale.hpp"

#include <QtTest>

using pane::daemon::BrightnessScale;

class BrightnessScaleTest : public QObject {
	Q_OBJECT

private slots:
	void toRaw();
	void toFraction();
	void roundTrip();
	void withMinimum();
};

void BrightnessScaleTest::toRaw() {
	QCOMPARE(BrightnessScale::toRaw(0.0, 255), 0U);
	QCOMPARE(BrightnessScale::toRaw(1.0, 255), 255U);
	QCOMPARE(BrightnessScale::toRaw(0.5, 100), 50U);
	QCOMPARE(BrightnessScale::toRaw(-0.2, 100), 0U);
	QCOMPARE(BrightnessScale::toRaw(1.7, 100), 100U);
	QCOMPARE(BrightnessScale::toRaw(0.5, 0), 0U);
}

void BrightnessScaleTest::toFraction() {
	QCOMPARE(BrightnessScale::toFraction(0, 255), 0.0);
	QCOMPARE(BrightnessScale::toFraction(255, 255), 1.0);
	QCOMPARE(BrightnessScale::toFraction(50, 100), 0.5);
	QCOMPARE(BrightnessScale::toFraction(300, 100), 1.0);
	QCOMPARE(BrightnessScale::toFraction(10, 0), 0.0);
}

void BrightnessScaleTest::roundTrip() {
	for (unsigned raw = 0; raw <= 96000; raw += 1200) {
		QCOMPARE(BrightnessScale::toRaw(
					 BrightnessScale::toFraction(raw, 96000), 96000),
			raw);
	}
}

void BrightnessScaleTest::withMinimum() {
	// A backlight whose lowest safe value is 1 (powerdevil's mapping).
	QCOMPARE(BrightnessScale::toRaw(0.0, 7, 1), 1U);
	QCOMPARE(BrightnessScale::toRaw(1.0, 7, 1), 7U);
	QCOMPARE(BrightnessScale::toRaw(0.5, 7, 1), 4U);
	QCOMPARE(BrightnessScale::toFraction(1, 7, 1), 0.0);
	QCOMPARE(BrightnessScale::toFraction(0, 7, 1), 0.0);
	QCOMPARE(BrightnessScale::toFraction(7, 7, 1), 1.0);
	QCOMPARE(BrightnessScale::toFraction(4, 7, 1), 0.5);
	QCOMPARE(BrightnessScale::toRaw(0.3, 1, 1), 1U);
	QCOMPARE(BrightnessScale::toFraction(1, 1, 1), 0.0);
	for (unsigned raw = 1; raw <= 1280; ++raw) {
		QCOMPARE(BrightnessScale::toRaw(
					 BrightnessScale::toFraction(raw, 1280, 1), 1280, 1),
			raw);
	}
}

QTEST_MAIN(BrightnessScaleTest)

#include "BrightnessScaleTest.moc"
